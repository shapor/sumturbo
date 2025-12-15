#!/usr/bin/env python3
"""
Benchmark runner for SumTurbo.

Runs all implementations against test files and records timing.
"""

import csv
import os
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path

# Configuration
ITERATIONS = 5
DATA_DIR = Path("data")
BUILD_DIR = Path("out")
IMPL_DIR = Path("implementations")
RESULTS_DIR = Path("results")

TEST_FILES = [
    "test_1mb.txt",
    "test_10mb.txt",
    "test_100mb.txt",
    "test_1gb.txt",
]


@dataclass
class Implementation:
    name: str
    command: list[str]
    needs_build: bool = False


# Define all implementations
IMPLEMENTATIONS = [
    Implementation("awk", ["bash", str(IMPL_DIR / "sum.sh")]),
    Implementation("python", ["python3", str(IMPL_DIR / "sum.py")]),
    Implementation("php", ["php", str(IMPL_DIR / "sum.php")]),
    Implementation("java", ["java", "-cp", str(BUILD_DIR), "Sum"], needs_build=True),
    Implementation("c_naive", [str(BUILD_DIR / "sum_naive")], needs_build=True),
    Implementation("c_optimized", [str(BUILD_DIR / "sum_optimized")], needs_build=True),
    Implementation("cpp", [str(BUILD_DIR / "sum_cpp")], needs_build=True),
    Implementation("c_asm_scalar", [str(BUILD_DIR / "sum_asm_scalar")], needs_build=True),
    Implementation("c_asm_simd", [str(BUILD_DIR / "sum_asm_simd")], needs_build=True),
]

# PGO is optional - only include if built
PGO_IMPL = Implementation("c_pgo", [str(BUILD_DIR / "sum_pgo")], needs_build=True)


def load_expected_sums() -> dict[str, tuple[int, int]]:
    """Load expected sums from checksums.txt."""
    checksums = {}
    checksum_file = DATA_DIR / "checksums.txt"
    if checksum_file.exists():
        with open(checksum_file) as f:
            for line in f:
                parts = line.strip().split()
                if len(parts) == 3:
                    checksums[parts[0]] = (int(parts[1]), int(parts[2]))
    return checksums


def run_implementation(impl: Implementation, test_file: Path) -> tuple[float, int, int]:
    """
    Run an implementation and return (elapsed_ms, bytes_in, bytes_out).
    Returns (-1, 0, 0) on error.
    """
    cmd = impl.command + [str(test_file)]

    try:
        start = time.perf_counter()
        result = subprocess.run(
            cmd,
            capture_output=True,
            text=True,
            timeout=600,  # 10 minute timeout
        )
        elapsed = time.perf_counter() - start

        if result.returncode != 0:
            print(f"    Error: {result.stderr.strip()}")
            return -1, 0, 0

        # Parse output: "<bytes_in> <bytes_out>"
        parts = result.stdout.strip().split()
        if len(parts) != 2:
            print(f"    Error: Invalid output format: {result.stdout.strip()}")
            return -1, 0, 0

        bytes_in = int(parts[0])
        bytes_out = int(parts[1])

        return elapsed * 1000, bytes_in, bytes_out

    except subprocess.TimeoutExpired:
        print(f"    Timeout!")
        return -1, 0, 0
    except Exception as e:
        print(f"    Exception: {e}")
        return -1, 0, 0


def check_implementation_available(impl: Implementation) -> bool:
    """Check if an implementation is available to run."""
    if impl.needs_build:
        # Check if binary exists
        binary = impl.command[0]
        if binary == "java":
            return (BUILD_DIR / "Sum.class").exists()
        return Path(binary).exists()
    return True


def main():
    print("SumTurbo Benchmark Runner")
    print("=" * 60)

    # Load expected sums
    expected = load_expected_sums()
    if not expected:
        print("Warning: No checksums.txt found. Cannot verify correctness.")
        print("Run 'make generate' first.")

    # Check available test files
    available_tests = [f for f in TEST_FILES if (DATA_DIR / f).exists()]
    if not available_tests:
        print("Error: No test files found. Run 'make generate' first.")
        sys.exit(1)

    print(f"Test files: {', '.join(available_tests)}")
    print(f"Iterations: {ITERATIONS}")
    print()

    # Filter to available implementations
    available_impls = []
    for impl in IMPLEMENTATIONS:
        if check_implementation_available(impl):
            available_impls.append(impl)
        else:
            print(f"Skipping {impl.name} (not built)")

    # Check for PGO
    if (BUILD_DIR / "sum_pgo").exists():
        available_impls.append(PGO_IMPL)
    else:
        print("Skipping c_pgo (not built - run 'make build-pgo')")

    print()
    print(f"Running {len(available_impls)} implementations...")
    print()

    # Ensure results directory exists
    RESULTS_DIR.mkdir(exist_ok=True)

    # Open CSV for results
    csv_path = RESULTS_DIR / "benchmark.csv"
    with open(csv_path, "w", newline="") as csvfile:
        writer = csv.writer(csvfile)
        writer.writerow([
            "implementation", "file", "file_size_mb", "iteration",
            "time_ms", "bytes_in", "bytes_out", "correct"
        ])

        for test_file in available_tests:
            file_path = DATA_DIR / test_file
            file_size_mb = file_path.stat().st_size / (1024 * 1024)
            expected_sums = expected.get(test_file, (None, None))

            print(f"Testing {test_file} ({file_size_mb:.1f} MB):")

            for impl in available_impls:
                print(f"  {impl.name}:", end=" ", flush=True)

                times = []
                bytes_in = bytes_out = 0
                correct = True

                for i in range(ITERATIONS):
                    elapsed, bi, bo = run_implementation(impl, file_path)
                    if elapsed < 0:
                        correct = False
                        break

                    times.append(elapsed)
                    bytes_in = bi
                    bytes_out = bo

                    # Verify correctness
                    if expected_sums[0] is not None:
                        if bi != expected_sums[0] or bo != expected_sums[1]:
                            print(f"INCORRECT! Expected ({expected_sums[0]}, {expected_sums[1]}), got ({bi}, {bo})")
                            correct = False
                            break

                if times:
                    avg_time = sum(times) / len(times)
                    min_time = min(times)
                    print(f"{avg_time:.2f} ms (min: {min_time:.2f} ms)")

                    # Write all iterations to CSV
                    for i, t in enumerate(times):
                        writer.writerow([
                            impl.name, test_file, f"{file_size_mb:.1f}", i + 1,
                            f"{t:.3f}", bytes_in, bytes_out, correct
                        ])
                else:
                    print("FAILED")

            print()

    print(f"Results written to {csv_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
