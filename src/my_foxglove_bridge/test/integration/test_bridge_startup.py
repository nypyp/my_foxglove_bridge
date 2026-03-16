import pathlib
import signal
import subprocess
import sys
import tempfile
import time


def write_config(directory: pathlib.Path, name: str, content: str) -> pathlib.Path:
    path = directory / name
    path.write_text(content, encoding="utf-8")
    return path


def run_process(executable: str, config_path: pathlib.Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [executable, "--config", str(config_path)],
        text=True,
        capture_output=True,
        timeout=5,
        check=False,
    )


def test_missing_config_path_fails() -> None:
    result = run_process(sys.argv[1], pathlib.Path("/tmp/does-not-exist.yaml"))

    assert result.returncode != 0
    assert "does not exist" in result.stderr


def test_invalid_yaml_fails() -> None:
    with tempfile.TemporaryDirectory() as tmp:
        path = write_config(pathlib.Path(tmp), "invalid.yaml", "server: [unterminated\n")
        result = run_process(sys.argv[1], path)

    assert result.returncode != 0
    assert "failed to parse configuration" in result.stderr


def test_invalid_port_fails() -> None:
    with tempfile.TemporaryDirectory() as tmp:
        path = write_config(pathlib.Path(tmp), "invalid_port.yaml", "server:\n  port: 100\n")
        result = run_process(sys.argv[1], path)

    assert result.returncode != 0
    assert "server.port must be in" in result.stderr


def test_valid_config_starts_before_termination() -> None:
    with tempfile.TemporaryDirectory() as tmp:
        path = write_config(
            pathlib.Path(tmp),
            "valid.yaml",
            "server:\n  host: 127.0.0.1\n  port: 8765\nbridge:\n  ros_to_ws_encoding: cdr\n",
        )
        process = subprocess.Popen(
            [sys.argv[1], "--config", str(path)],
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        time.sleep(1)
        process.send_signal(signal.SIGTERM)
        stdout, stderr = process.communicate(timeout=5)

    combined = f"{stdout}\n{stderr}"
    assert "startup failed" not in combined
