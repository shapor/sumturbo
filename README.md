# SumTurbo

A performance benchmark comparing programming languages and optimization techniques on a simple task: summing integers from Apache-style log files.

**The journey from Python to optimized C: 68x speedup.**

## The Task

Sum two columns of integers from space-delimited log files:
```
12345 67890
42 1337
...
```

## Results (1GB file)

| Rank | Implementation | Time | Throughput | Technique |
|------|----------------|------|------------|-----------|
| 1 | c_threaded | 314ms | 3.2 GB/s | 4 threads + mmap |
| 2 | c_mmap | 756ms | 1.35 GB/s | memory-mapped I/O |
| 3 | c_simd_scan | 810ms | 1.26 GB/s | SSE2 delimiter scan |
| 4 | c_optimized | 1,044ms | 0.98 GB/s | manual parsing |
| ... | | | | |
| 14 | c_naive | 7,324ms | 0.14 GB/s | fscanf |
| 16 | java | 10,211ms | 0.10 GB/s | BufferedReader |
| 17 | python | 21,348ms | 0.05 GB/s | "dog shit slow" |
| 18 | awk | 32,868ms | 0.03 GB/s | classic Unix |

## Quick Start

```bash
make generate    # Create test data (1MB, 10MB, 100MB, 1GB)
make build       # Compile all implementations
make benchmark   # Run benchmarks → results/benchmark.csv
```

## What We Learned

**What works:**
- Multi-threading (embarrassingly parallel)
- mmap > fread (zero-copy I/O)
- Manual parsing > scanf (7x faster)

**What backfired:**
- Branchless parsing (3x slower - branch predictors are good!)
- Lookup tables (cache misses hurt)
- Hand-written assembly (compilers are better)

## Background

This reproduces a classic early-2000s experiment where a Python script for summing Apache log bytes was "dog shit slow" - slower than AWK. The quest for performance led through PHP, Java, C, C++, and hand-optimized assembly.

See [project.md](project.md) for detailed analysis of all 19 implementations.

## Implementations

```
implementations/
├── sum.sh          # AWK one-liner
├── sum.py          # Python (the slow baseline)
├── sum.php         # PHP with BCMath
├── Sum.java        # Java BufferedReader
├── sum_naive.c     # C with fscanf
├── sum_optimized.c # C manual parsing + fread
├── sum_mmap.c      # C with mmap
├── sum_threaded.c  # C multi-threaded (fastest!)
├── sum_simd_scan.c # C with SSE2
├── sum_*.S         # x86-64 assembly attempts
└── ...             # Various optimization experiments
```

## License

Public domain. Do whatever you want with it.
