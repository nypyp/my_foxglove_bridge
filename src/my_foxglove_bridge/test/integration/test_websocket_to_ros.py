import pathlib
import signal
import subprocess
import sys
import tempfile
import time


def write_config(config_dir: pathlib.Path, port: int) -> pathlib.Path:
    config_path = config_dir / "bridge_ws_to_ros.yaml"
    config_path.write_text(
        "\n".join(
            [
                "server:",
                "  host: 127.0.0.1",
                f"  port: {port}",
                "bridge:",
                "  ros_to_ws_encoding: cdr",
                "  topic_discovery_interval_ms: 100",
            ]
        )
        + "\n",
        encoding="utf-8",
    )
    return config_path


def run_command(
    args: list[str], timeout: float = 20.0
) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        args, text=True, capture_output=True, timeout=timeout, check=False
    )


def test_websocket_to_ros_publish_flow_via_reference_client() -> None:
    bridge_executable = sys.argv[1]
    client_executable = sys.argv[2]
    port = 9876

    with tempfile.TemporaryDirectory() as tmp:
        config_path = write_config(pathlib.Path(tmp), port)
        bridge = subprocess.Popen(
            [bridge_executable, "--config", str(config_path)],
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )

        try:
            time.sleep(1.0)

            script_path = pathlib.Path(tmp) / "ws_client_script.txt"
            script_path.write_text(
                "\n".join(
                    [
                        "advertise 81 /integration_in std_msgs/msg/String json",
                        'publish 81 {"data":"hello integration"}',
                        "exit",
                    ]
                )
                + "\n",
                encoding="utf-8",
            )

            subscriber = subprocess.Popen(
                [
                    "ros2",
                    "topic",
                    "echo",
                    "/integration_in",
                    "std_msgs/msg/String",
                    "--once",
                ],
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
            )
            time.sleep(0.5)

            ws_client = run_command(
                [
                    client_executable,
                    "--server",
                    f"ws://127.0.0.1:{port}",
                    "--script",
                    str(script_path),
                ],
                timeout=30.0,
            )

            subscriber_out, subscriber_err = subscriber.communicate(timeout=10)

            assert ws_client.returncode == 0, ws_client.stdout + "\n" + ws_client.stderr
            assert "Published payload on client channel 81" in ws_client.stdout
            assert "hello integration" in subscriber_out, (
                subscriber_out + "\n" + subscriber_err
            )
        finally:
            if bridge.poll() is None:
                bridge.send_signal(signal.SIGTERM)
            try:
                bridge_stdout, bridge_stderr = bridge.communicate(timeout=5)
            except subprocess.TimeoutExpired:
                bridge.kill()
                bridge_stdout, bridge_stderr = bridge.communicate(timeout=5)
            assert "startup failed" not in (bridge_stdout + "\n" + bridge_stderr)
