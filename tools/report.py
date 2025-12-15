#!/usr/bin/env python3
"""
Report generator for SumTurbo benchmarks.

Generates charts and summary from benchmark.csv.
"""

import csv
import os
import sys
from collections import defaultdict
from pathlib import Path

try:
    import matplotlib.pyplot as plt
    import matplotlib.ticker as ticker
    HAS_MATPLOTLIB = True
except ImportError:
    HAS_MATPLOTLIB = False
    print("Warning: matplotlib not installed. Charts will not be generated.")
    print("Install with: pip install matplotlib")

RESULTS_DIR = Path("results")
CHARTS_DIR = RESULTS_DIR / "charts"
CSV_PATH = RESULTS_DIR / "benchmark.csv"


def load_results() -> dict:
    """Load benchmark results from CSV."""
    results = defaultdict(lambda: defaultdict(list))

    with open(CSV_PATH) as f:
        reader = csv.DictReader(f)
        for row in reader:
            impl = row["implementation"]
            file = row["file"]
            time_ms = float(row["time_ms"])
            results[file][impl].append(time_ms)

    return results


def calculate_stats(times: list[float]) -> dict:
    """Calculate statistics for a list of times."""
    if not times:
        return {"min": 0, "max": 0, "avg": 0, "median": 0}

    sorted_times = sorted(times)
    n = len(sorted_times)
    median = sorted_times[n // 2] if n % 2 else (sorted_times[n // 2 - 1] + sorted_times[n // 2]) / 2

    return {
        "min": min(times),
        "max": max(times),
        "avg": sum(times) / len(times),
        "median": median,
    }


def generate_bar_chart(results: dict, test_file: str, output_path: Path):
    """Generate a bar chart for a single test file."""
    data = results[test_file]

    implementations = sorted(data.keys())
    avg_times = [calculate_stats(data[impl])["avg"] for impl in implementations]

    # Sort by time for better visualization
    sorted_pairs = sorted(zip(implementations, avg_times), key=lambda x: x[1])
    implementations, avg_times = zip(*sorted_pairs) if sorted_pairs else ([], [])

    fig, ax = plt.subplots(figsize=(12, 6))

    colors = plt.cm.viridis([i / len(implementations) for i in range(len(implementations))])
    bars = ax.barh(implementations, avg_times, color=colors)

    ax.set_xlabel("Time (ms)")
    ax.set_title(f"SumTurbo Benchmark: {test_file}")
    ax.xaxis.set_major_formatter(ticker.FuncFormatter(lambda x, p: f"{x:,.0f}"))

    # Add value labels on bars
    for bar, time in zip(bars, avg_times):
        width = bar.get_width()
        ax.text(width + max(avg_times) * 0.01, bar.get_y() + bar.get_height() / 2,
                f"{time:,.1f} ms", va="center", fontsize=9)

    plt.tight_layout()
    plt.savefig(output_path, dpi=150, bbox_inches="tight")
    plt.close()
    print(f"  Generated {output_path}")


def generate_scaling_chart(results: dict, output_path: Path):
    """Generate a chart showing time vs file size for all implementations."""
    # Group by implementation
    impl_data = defaultdict(dict)

    file_sizes = {
        "test_1mb.txt": 1,
        "test_10mb.txt": 10,
        "test_100mb.txt": 100,
        "test_1gb.txt": 1000,
    }

    for test_file, data in results.items():
        if test_file not in file_sizes:
            continue
        size = file_sizes[test_file]
        for impl, times in data.items():
            impl_data[impl][size] = calculate_stats(times)["avg"]

    fig, ax = plt.subplots(figsize=(12, 8))

    for impl in sorted(impl_data.keys()):
        sizes = sorted(impl_data[impl].keys())
        times = [impl_data[impl][s] for s in sizes]
        ax.plot(sizes, times, marker="o", label=impl, linewidth=2, markersize=8)

    ax.set_xlabel("File Size (MB)")
    ax.set_ylabel("Time (ms)")
    ax.set_title("SumTurbo Scaling: Time vs File Size")
    ax.set_xscale("log")
    ax.set_yscale("log")
    ax.legend(bbox_to_anchor=(1.05, 1), loc="upper left")
    ax.grid(True, alpha=0.3)
    ax.xaxis.set_major_formatter(ticker.FuncFormatter(lambda x, p: f"{x:,.0f}"))
    ax.yaxis.set_major_formatter(ticker.FuncFormatter(lambda x, p: f"{x:,.0f}"))

    plt.tight_layout()
    plt.savefig(output_path, dpi=150, bbox_inches="tight")
    plt.close()
    print(f"  Generated {output_path}")


def generate_throughput_chart(results: dict, output_path: Path):
    """Generate a chart showing throughput (MB/s) for each implementation."""
    file_sizes = {
        "test_1mb.txt": 1,
        "test_10mb.txt": 10,
        "test_100mb.txt": 100,
        "test_1gb.txt": 1000,
    }

    # Use largest file for throughput comparison
    largest_file = "test_1gb.txt"
    if largest_file not in results:
        # Fall back to largest available
        for f in reversed(list(file_sizes.keys())):
            if f in results:
                largest_file = f
                break
        else:
            print("  No data for throughput chart")
            return

    data = results[largest_file]
    size_mb = file_sizes[largest_file]

    implementations = sorted(data.keys())
    throughputs = []
    for impl in implementations:
        avg_time_ms = calculate_stats(data[impl])["avg"]
        if avg_time_ms > 0:
            throughput = size_mb / (avg_time_ms / 1000)  # MB/s
        else:
            throughput = 0
        throughputs.append(throughput)

    # Sort by throughput
    sorted_pairs = sorted(zip(implementations, throughputs), key=lambda x: x[1], reverse=True)
    implementations, throughputs = zip(*sorted_pairs) if sorted_pairs else ([], [])

    fig, ax = plt.subplots(figsize=(12, 6))

    colors = plt.cm.plasma([i / len(implementations) for i in range(len(implementations))])
    bars = ax.barh(implementations, throughputs, color=colors)

    ax.set_xlabel("Throughput (MB/s)")
    ax.set_title(f"SumTurbo Throughput ({largest_file})")

    # Add value labels on bars
    for bar, tp in zip(bars, throughputs):
        width = bar.get_width()
        ax.text(width + max(throughputs) * 0.01, bar.get_y() + bar.get_height() / 2,
                f"{tp:,.1f} MB/s", va="center", fontsize=9)

    plt.tight_layout()
    plt.savefig(output_path, dpi=150, bbox_inches="tight")
    plt.close()
    print(f"  Generated {output_path}")


def generate_markdown_summary(results: dict):
    """Generate a markdown summary table."""
    file_sizes = {
        "test_1mb.txt": "1 MB",
        "test_10mb.txt": "10 MB",
        "test_100mb.txt": "100 MB",
        "test_1gb.txt": "1 GB",
    }

    # Collect all implementations
    all_impls = set()
    for data in results.values():
        all_impls.update(data.keys())
    all_impls = sorted(all_impls)

    print("\n## Summary Table\n")
    print("| Implementation |", " | ".join(file_sizes.values()), "|")
    print("|" + "----|" * (len(file_sizes) + 1))

    for impl in all_impls:
        row = [f"| {impl}"]
        for test_file in file_sizes.keys():
            if test_file in results and impl in results[test_file]:
                avg = calculate_stats(results[test_file][impl])["avg"]
                row.append(f"{avg:,.1f} ms")
            else:
                row.append("-")
        print(" | ".join(row) + " |")

    print()


def main():
    print("SumTurbo Report Generator")
    print("=" * 60)

    if not CSV_PATH.exists():
        print(f"Error: {CSV_PATH} not found. Run 'make benchmark' first.")
        sys.exit(1)

    # Load results
    results = load_results()
    print(f"Loaded results for {len(results)} test files")

    # Generate markdown summary
    generate_markdown_summary(results)

    # Generate charts
    if HAS_MATPLOTLIB:
        CHARTS_DIR.mkdir(parents=True, exist_ok=True)
        print("Generating charts:")

        # Bar charts for each test file
        for test_file in results.keys():
            safe_name = test_file.replace(".txt", "").replace("_", "-")
            generate_bar_chart(results, test_file, CHARTS_DIR / f"bar-{safe_name}.png")

        # Scaling chart
        generate_scaling_chart(results, CHARTS_DIR / "scaling.png")

        # Throughput chart
        generate_throughput_chart(results, CHARTS_DIR / "throughput.png")

        print(f"\nCharts saved to {CHARTS_DIR}/")
    else:
        print("\nSkipping chart generation (matplotlib not available)")

    return 0


if __name__ == "__main__":
    sys.exit(main())
