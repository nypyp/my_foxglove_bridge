import base64
import json
import os
import pathlib
import secrets
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import time


def pick_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
        probe.bind(("127.0.0.1", 0))
        return int(probe.getsockname()[1])


def write_config(config_dir: pathlib.Path, port: int, encoding: str) -> pathlib.Path:
    config_path = config_dir / f"bridge_{encoding}.yaml"
    config_path.write_text(
        "\n".join(
            [
                "server:",
                "  host: 127.0.0.1",
                f"  port: {port}",
                "bridge:",
                f"  ros_to_ws_encoding: {encoding}",
                "  topic_discovery_interval_ms: 100",
            ]
        )
        + "\n",
        encoding="utf-8",
    )
    return config_path


def wait_for_port(port: int, timeout: float = 5.0) -> None:
    deadline = time.time() + timeout
    while time.time() < deadline:
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
            sock.settimeout(0.2)
            if sock.connect_ex(("127.0.0.1", port)) == 0:
                return
        time.sleep(0.05)
    raise AssertionError(f"bridge_server did not open port {port} in time")


def start_bridge_server(
    executable: str, config_path: pathlib.Path
) -> subprocess.Popen[str]:
    process = subprocess.Popen(
        [executable, "--config", str(config_path)],
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    wait_for_port(read_port_from_config(config_path))
    return process


def read_port_from_config(config_path: pathlib.Path) -> int:
    for line in config_path.read_text(encoding="utf-8").splitlines():
        stripped = line.strip()
        if stripped.startswith("port:"):
            return int(stripped.split(":", 1)[1].strip())
    raise AssertionError("port not found in config")


def start_topic_publisher(topic: str, message: str) -> subprocess.Popen[str]:
    return subprocess.Popen(
        [
            "ros2",
            "topic",
            "pub",
            topic,
            "std_msgs/msg/String",
            f"{{data: '{message}'}}",
            "-r",
            "5",
        ],
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )


def connect_websocket(port: int) -> socket.socket:
    sock = socket.create_connection(("127.0.0.1", port), timeout=5)
    websocket_key = base64.b64encode(secrets.token_bytes(16)).decode("ascii")
    handshake = (
        f"GET / HTTP/1.1\r\n"
        f"Host: 127.0.0.1:{port}\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        f"Sec-WebSocket-Key: {websocket_key}\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Protocol: foxglove.sdk.v1\r\n\r\n"
    )
    sock.sendall(handshake.encode("utf-8"))
    response = recv_http_response(sock)
    assert "101 Switching Protocols" in response, response
    assert "sec-websocket-protocol: foxglove.sdk.v1" in response.lower(), response
    return sock


def recv_http_response(sock: socket.socket) -> str:
    payload = bytearray()
    while b"\r\n\r\n" not in payload:
        chunk = sock.recv(4096)
        if not chunk:
            raise AssertionError("websocket handshake closed unexpectedly")
        payload.extend(chunk)
    return payload.decode("utf-8", errors="replace")


def recv_exact(sock: socket.socket, size: int) -> bytes:
    payload = bytearray()
    while len(payload) < size:
        chunk = sock.recv(size - len(payload))
        if not chunk:
            raise AssertionError("socket closed while receiving websocket frame")
        payload.extend(chunk)
    return bytes(payload)


def recv_ws_frame(sock: socket.socket, timeout: float = 5.0) -> tuple[int, bytes]:
    sock.settimeout(timeout)
    first, second = recv_exact(sock, 2)
    opcode = first & 0x0F
    payload_length = second & 0x7F

    if payload_length == 126:
        payload_length = struct.unpack("!H", recv_exact(sock, 2))[0]
    elif payload_length == 127:
        payload_length = struct.unpack("!Q", recv_exact(sock, 8))[0]

    masked = (second & 0x80) != 0
    mask = recv_exact(sock, 4) if masked else b""
    payload = bytearray(recv_exact(sock, payload_length))
    if masked:
        for index in range(payload_length):
            payload[index] ^= mask[index % 4]
    return opcode, bytes(payload)


def send_text_frame(sock: socket.socket, payload: str) -> None:
    encoded = payload.encode("utf-8")
    frame = bytearray([0x81])
    mask = secrets.token_bytes(4)
    payload_length = len(encoded)
    if payload_length < 126:
        frame.append(0x80 | payload_length)
    elif payload_length < (1 << 16):
        frame.append(0x80 | 126)
        frame.extend(struct.pack("!H", payload_length))
    else:
        frame.append(0x80 | 127)
        frame.extend(struct.pack("!Q", payload_length))
    frame.extend(mask)
    frame.extend(encoded[index] ^ mask[index % 4] for index in range(payload_length))
    sock.sendall(frame)


def wait_for_channel(sock: socket.socket, topic: str) -> dict[str, object]:
    deadline = time.time() + 10.0
    while time.time() < deadline:
        opcode, payload = recv_ws_frame(sock, timeout=deadline - time.time())
        if opcode != 0x1:
            continue
        message = json.loads(payload.decode("utf-8"))
        if message.get("op") != "advertise":
            continue
        for channel in message.get("channels", []):
            if channel.get("topic") == topic:
                return channel
    raise AssertionError(f"timed out waiting for advertised channel {topic}")


def wait_for_binary_message(sock: socket.socket, subscription_id: int) -> bytes:
    deadline = time.time() + 10.0
    while time.time() < deadline:
        opcode, payload = recv_ws_frame(sock, timeout=deadline - time.time())
        if opcode != 0x2:
            continue
        assert payload[0] == 1, payload
        received_subscription_id = struct.unpack("<I", payload[1:5])[0]
        if received_subscription_id != subscription_id:
            continue
        return payload[13:]
    raise AssertionError("timed out waiting for binary message frame")


def stop_process(process: subprocess.Popen[str]) -> tuple[str, str]:
    if process.poll() is None:
        process.send_signal(signal.SIGTERM)
    try:
        stdout, stderr = process.communicate(timeout=5)
    except subprocess.TimeoutExpired:
        process.kill()
        stdout, stderr = process.communicate(timeout=5)
    return stdout, stderr


def assert_clean_exit(process: subprocess.Popen[str], name: str) -> None:
    stdout, stderr = stop_process(process)
    if name == "publisher" and "publishing #" in stdout:
        return
    allowed_codes = {0, -signal.SIGTERM, -signal.SIGINT}
    if name == "publisher":
        allowed_codes.add(1)
    assert process.returncode in allowed_codes, f"{name} failed: {stdout}\n{stderr}"


def run_ros_to_websocket_case(executable: str, encoding: str) -> None:
    topic = f"/integration_{encoding}"
    message_text = f"hello {encoding}"

    with tempfile.TemporaryDirectory() as tmp:
        config_path = write_config(pathlib.Path(tmp), pick_port(), encoding)
        bridge_server = start_bridge_server(executable, config_path)
        publisher = start_topic_publisher(topic, message_text)
        websocket = None

        try:
            time.sleep(1.0)
            websocket = connect_websocket(read_port_from_config(config_path))
            channel = wait_for_channel(websocket, topic)
            assert channel["encoding"] == encoding

            subscription_id = 1
            send_text_frame(
                websocket,
                json.dumps(
                    {
                        "op": "subscribe",
                        "subscriptions": [
                            {"id": subscription_id, "channelId": channel["id"]}
                        ],
                    }
                ),
            )

            payload = wait_for_binary_message(websocket, subscription_id)
            if encoding == "cdr":
                assert message_text.encode("utf-8") in payload
            else:
                decoded = json.loads(payload.decode("utf-8"))
                assert decoded["topic_type"] == "std_msgs/msg/String"
                assert decoded["payload_size"] > 0
        finally:
            if websocket is not None:
                websocket.close()
            assert_clean_exit(publisher, "publisher")
            bridge_stdout, bridge_stderr = stop_process(bridge_server)
            assert "startup failed" not in f"{bridge_stdout}\n{bridge_stderr}"


def test_ros_to_websocket_cdr_delivery() -> None:
    run_ros_to_websocket_case(sys.argv[1], "cdr")


def test_ros_to_websocket_json_delivery() -> None:
    run_ros_to_websocket_case(sys.argv[1], "json")


if __name__ == "__main__":
    test_ros_to_websocket_cdr_delivery()
    test_ros_to_websocket_json_delivery()
