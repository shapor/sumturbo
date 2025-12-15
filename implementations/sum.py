#!/usr/bin/env python3
"""
Python implementation - the "dog shit slow" version.

This is the naive line-by-line implementation that was slower than AWK.
"""

import sys


def sum_naive(filename: str) -> tuple[int, int]:
    """Naive line-by-line implementation."""
    total_in = 0
    total_out = 0

    with open(filename, "r") as f:
        for line in f:
            parts = line.split()
            total_in += int(parts[0])
            total_out += int(parts[1])

    return total_in, total_out


def main():
    if len(sys.argv) != 2:
        print(f"Usage: {sys.argv[0]} <filename>", file=sys.stderr)
        sys.exit(1)

    total_in, total_out = sum_naive(sys.argv[1])
    print(f"{total_in} {total_out}")


if __name__ == "__main__":
    main()
