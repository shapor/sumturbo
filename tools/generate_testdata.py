#!/usr/bin/env python3
"""
Generate test data files for SumTurbo benchmark.

Creates files with format: "<bytes_in> <bytes_out>\n"
Uses fixed seed for reproducibility.
"""

import os
import random
import sys

# Configuration
SEED = 42
DATA_DIR = "data"
MAX_BYTES = 10_000_000  # 10MB max per value (realistic web traffic)

# File sizes to generate (approximate, will be slightly over due to line boundaries)
FILE_SIZES = {
    "test_1mb.txt": 1 * 1024 * 1024,
    "test_10mb.txt": 10 * 1024 * 1024,
    "test_100mb.txt": 100 * 1024 * 1024,
    "test_1gb.txt": 1024 * 1024 * 1024,
}


def generate_file(filename: str, target_size: int, rng: random.Random) -> tuple[int, int]:
    """
    Generate a test file with random byte values.

    Returns (total_bytes_in, total_bytes_out) for verification.
    """
    filepath = os.path.join(DATA_DIR, filename)
    total_in = 0
    total_out = 0
    bytes_written = 0
    lines = 0

    print(f"  Generating {filename} ({target_size / 1024 / 1024:.0f} MB)...", end=" ", flush=True)

    with open(filepath, "w") as f:
        while bytes_written < target_size:
            # Generate random byte values
            # Use different distributions for variety:
            # - Most values small (typical small requests)
            # - Some medium (page loads)
            # - Few large (file downloads)
            r = rng.random()
            if r < 0.7:
                # 70% small values (0-100KB)
                bytes_in = rng.randint(0, 100_000)
                bytes_out = rng.randint(0, 100_000)
            elif r < 0.95:
                # 25% medium values (100KB - 1MB)
                bytes_in = rng.randint(100_000, 1_000_000)
                bytes_out = rng.randint(100_000, 1_000_000)
            else:
                # 5% large values (1MB - 10MB)
                bytes_in = rng.randint(1_000_000, MAX_BYTES)
                bytes_out = rng.randint(1_000_000, MAX_BYTES)

            line = f"{bytes_in} {bytes_out}\n"
            f.write(line)

            total_in += bytes_in
            total_out += bytes_out
            bytes_written += len(line)
            lines += 1

    print(f"done ({lines:,} lines, {bytes_written:,} bytes)")
    return total_in, total_out


def main():
    # Ensure data directory exists
    os.makedirs(DATA_DIR, exist_ok=True)

    # Initialize RNG with fixed seed
    rng = random.Random(SEED)

    print("SumTurbo Test Data Generator")
    print("=" * 40)
    print(f"Seed: {SEED}")
    print(f"Max bytes per value: {MAX_BYTES:,}")
    print()

    # Generate all files
    checksums = {}
    for filename, size in FILE_SIZES.items():
        # Reset RNG for each file so smaller files are subsets
        # (useful for debugging - 1MB should match first 1MB of larger files)
        file_rng = random.Random(SEED)
        total_in, total_out = generate_file(filename, size, file_rng)
        checksums[filename] = (total_in, total_out)

    print()
    print("Expected sums (for verification):")
    print("-" * 40)
    for filename, (total_in, total_out) in checksums.items():
        print(f"  {filename}:")
        print(f"    bytes_in:  {total_in:,}")
        print(f"    bytes_out: {total_out:,}")

    # Write checksums to file for benchmark verification
    checksum_file = os.path.join(DATA_DIR, "checksums.txt")
    with open(checksum_file, "w") as f:
        for filename, (total_in, total_out) in checksums.items():
            f.write(f"{filename} {total_in} {total_out}\n")
    print(f"\nChecksums written to {checksum_file}")

    print("\nDone!")
    return 0


if __name__ == "__main__":
    sys.exit(main())
