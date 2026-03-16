import json
import pathlib
import subprocess
import sys


def test_performance_matrix_emits_regression_artifact() -> None:
    benchmark_executable = pathlib.Path(sys.argv[1])
    results_path = pathlib.Path(sys.argv[2])
    results_path.parent.mkdir(parents=True, exist_ok=True)

    completed = subprocess.run(
        [
            str(benchmark_executable),
            "--results-path",
            str(results_path),
            "--clients",
            "50",
            "--messages-per-client",
            "256",
            "--payload-bytes",
            "512",
        ],
        text=True,
        capture_output=True,
        timeout=30,
        check=False,
    )

    assert completed.returncode == 0, completed.stderr or completed.stdout
    assert results_path.exists()

    results = json.loads(results_path.read_text(encoding="utf-8"))

    assert results["p95_latency_ms"] <= 10.0
    assert results["throughput_msgs_per_sec"] >= 1000.0
    assert results["concurrent_clients"] >= 50

    callback_groups = results["callback_groups"]
    assert callback_groups["discovery"] == "reentrant"
    assert callback_groups["client_io"] == "mutually_exclusive"
    assert callback_groups["executor_threads"] >= 2

    cpu_profile = results["cpu_profile"]
    assert cpu_profile["sample_type"] == "clock_thread_cputime_id"
    assert cpu_profile["single_thread_bottleneck"] is False
    assert len(cpu_profile["thread_cpu_seconds"]) == 50
