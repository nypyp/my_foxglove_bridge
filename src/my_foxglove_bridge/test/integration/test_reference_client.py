import subprocess
import sys
import tempfile
from pathlib import Path


def test_reference_client_scripted_commands() -> None:
    ws_client = sys.argv[1]

    with tempfile.TemporaryDirectory() as tmp:
        script_path = Path(tmp) / "commands.txt"
        script_path.write_text(
            "\n".join(
                [
                    "help",
                    "subscribe /quickstart_out",
                    "advertise 81 /reference_client_in std_msgs/msg/String json",
                    'publish 81 {"data":"hello from reference client"}',
                    "exit",
                ]
            )
            + "\n",
            encoding="utf-8",
        )

        result = subprocess.run(
            [
                ws_client,
                "--server",
                "ws://127.0.0.1:8765",
                "--script",
                str(script_path),
            ],
            text=True,
            capture_output=True,
            timeout=15,
            check=False,
        )

    assert result.returncode == 0, result.stdout + "\n" + result.stderr
    assert "Connected to ws://127.0.0.1:8765" in result.stdout
    assert "Subscribed to /quickstart_out" in result.stdout
    assert "Advertised client channel 81" in result.stdout
    assert "Published payload on client channel 81" in result.stdout
