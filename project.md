# SumTurbo Benchmark Experiment

## Overview

This experiment reproduces a classic early-2000s performance benchmark comparing different programming languages and optimization techniques on the task of summing accounting data from Apache web server logs.

## Historical Context

The original experiment arose from a production need to sum byte counts from Apache custom log files. The original shell script with AWK overflowed 32-bit integers. A colleague named Phil wrote a Python version that was "dog shit slow" - slower than AWK. This sparked a multi-language performance comparison including Python, PHP, Java, C, C++, and hand-optimized assembly.

## Task Description

**Input format:** Space-delimited log files with two integers per line:
```
<bytes_in> <bytes_out>
```

**Task:** Read the entire file and compute the sum of all `bytes_in` values and all `bytes_out` values.

**Output format:**
```
<total_bytes_in> <total_bytes_out>
```

## Test Data

| File | Size | Lines | Characteristics |
|------|------|-------|-----------------|
| test_1mb.txt | 1 MB | ~83K | Quick sanity test |
| test_10mb.txt | 10 MB | ~836K | Warm-up size |
| test_100mb.txt | 100 MB | ~8.4M | Memory pressure begins |
| test_1gb.txt | 1 GB | ~85.6M | I/O and parsing dominated |

**Value distribution:**
- 70% small values (0-100KB) - typical small requests
- 25% medium values (100KB-1MB) - page loads
- 5% large values (1MB-10MB) - file downloads

All files generated with seed=42 for reproducibility.

---

## Implementation Deep Dive

### Category 1: Interpreted Languages

#### AWK (`awk`)
The classic Unix approach - a one-liner that's surprisingly capable:

```bash
awk '{s1+=$1; s2+=$2} END {print s1, s2}' "$1"
```

AWK is purpose-built for this exact pattern: field splitting and accumulation. Despite being interpreted, it's highly optimized for text processing. However, it still parses the entire line structure and maintains field separation overhead.

**Result:** ~33 seconds for 1GB. Slower than expected because modern AWK implementations prioritize correctness and features over raw speed.

---

#### Python (`python`)
The "dog shit slow" version - naive line-by-line processing:

```python
for line in f:
    parts = line.split()
    total_in += int(parts[0])
    total_out += int(parts[1])
```

Every line involves: string allocation, split creating a list, two string→int conversions via Python's arbitrary-precision integers. The GIL, dynamic typing, and interpreter overhead compound.

**Result:** ~21 seconds for 1GB. Lives up to its reputation.

---

#### PHP (`php`)
Similar approach with BCMath for large number handling:

```php
while (($line = fgets($fp)) !== false) {
    $parts = explode(' ', trim($line));
    $total_in = bcadd($total_in, $parts[0]);
}
```

BCMath ensures arbitrary precision but adds overhead. PHP's string handling is reasonably fast but can't compete with compiled code.

**Result:** Not tested (PHP not installed), but expected ~15-25 seconds range.

---

### Category 2: JIT-Compiled (Java)

#### Java (`java`)
BufferedReader with String.split():

```java
while ((line = reader.readLine()) != null) {
    String[] parts = line.split(" ");
    totalIn += Long.parseLong(parts[0]);
    totalOut += Long.parseLong(parts[1]);
}
```

Java's JIT compiler optimizes hot loops, but `split()` creates garbage (regex compilation, String arrays). `BufferedReader` helps I/O but the parsing overhead remains.

**Result:** ~10 seconds for 1GB. JIT helps significantly vs pure interpreters, but String handling hurts.

---

### Category 3: C/C++ Baseline

#### C++ (`cpp`)
C++ using C-style I/O (because iostream is notoriously slow):

```cpp
while (fscanf(fp, "%lu %lu", &bytes_in, &bytes_out) == 2) {
    total_in += bytes_in;
    total_out += bytes_out;
}
```

Essentially identical to c_naive - same fscanf overhead. We avoided iostream because `std::cin >> x` is even slower due to sync_with_stdio and locale handling.

**Result:** ~6,859ms for 1GB. Same ballpark as c_naive.

---

#### C Naive (`c_naive`)
The simplest C approach using standard library:

```c
while (fscanf(fp, "%lu %lu", &bytes_in, &bytes_out) == 2) {
    total_in += bytes_in;
    total_out += bytes_out;
}
```

`fscanf` is convenient but expensive: it parses format strings, handles multiple conversion specifiers, manages buffering internally, and does extensive error checking.

**Result:** ~7.3 seconds for 1GB. The `fscanf` overhead is ~7x vs manual parsing!

---

#### C with PGO (`c_pgo`)
Same code as naive, but compiled with Profile-Guided Optimization:

```bash
# Phase 1: Instrument
gcc -O3 -fprofile-generate -o sum_pgo_instr sum_pgo.c
# Phase 2: Profile
./sum_pgo_instr test_10mb.txt
# Phase 3: Optimize
gcc -O3 -fprofile-use -o sum_pgo sum_pgo.c
```

PGO helps the compiler make better branch prediction hints and inlining decisions based on actual runtime behavior.

**Result:** ~8.8 seconds for 1GB. Minimal improvement because the hot loop is simple - PGO shines with complex control flow.

---

### Category 4: Manual Parsing

The key insight: **avoid scanf entirely**. Parse digits manually with a tight loop:

```c
static inline const char* parse_uint64(const char* p, uint64_t* out) {
    uint64_t val = 0;
    while (*p >= '0' && *p <= '9') {
        val = val * 10 + (*p - '0');
        p++;
    }
    *out = val;
    return p;
}
```

This compiles to just a few instructions: load byte, subtract '0', multiply-add, increment pointer, branch.

---

#### C Optimized (`c_optimized`)
Manual parsing with buffered fread():

```c
char *buffer = malloc(1024 * 1024);  // 1MB buffer
while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, fp)) > 0) {
    const char *p = buffer;
    while (p < end) {
        p = parse_uint64(p, &bytes_in);
        p++;  // skip space
        p = parse_uint64(p, &bytes_out);
        p++;  // skip newline
        total_in += bytes_in;
        total_out += bytes_out;
    }
}
```

Large buffer reduces syscall overhead. Manual parsing eliminates format string interpretation.

**Result:** ~1,044ms for 1GB (0.98 GB/s). 7x faster than fscanf!

---

#### State Machine (`c_statemachine`)
Single-loop state machine - minimal branching:

```c
while (p < end) {
    unsigned char c = *p++;
    if (c >= '0' && c <= '9') {
        current = current * 10 + (c - '0');
    } else if (c == ' ') {
        total_in += current;
        current = 0;
    } else if (c == '\n') {
        total_out += current;
        current = 0;
    }
}
```

Processes one byte at a time with predictable branches. The state is implicit (alternating between first and second number).

**Result:** ~1,041ms for 1GB. Nearly identical to c_optimized - same core technique.

---

### Category 5: I/O Optimization

#### Memory Mapped (`c_mmap`)
Zero-copy file access via mmap():

```c
char *data = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
madvise(data, file_size, MADV_SEQUENTIAL | MADV_WILLNEED);

const char *p = data;
while (p < end) {
    p = parse_uint64(p, &bytes_in);
    // ...
}
```

`mmap` maps the file directly into virtual memory - no copying into userspace buffers. `MADV_SEQUENTIAL` tells the kernel to prefetch aggressively.

**Historical note:** `madvise()` with `MADV_SEQUENTIAL` was available in Linux 2.4.0 (2001), so this technique would have worked in the original 2004 experiment. However, early implementations only did "more readahead" - the "drop pages behind" optimization came later (~2008+). Modern kernels are significantly better at this.

**Result:** ~756ms for 1GB (1.35 GB/s). ~1.4x faster than fread()!

---

#### Loop Unrolling (`c_unrolled`)
Process 4 lines per iteration to reduce loop overhead:

```c
while (p < end - 256) {  // Room for 4 max-length lines
    p = parse_line(p, &bi1, &bo1);
    p = parse_line(p, &bi2, &bo2);
    p = parse_line(p, &bi3, &bo3);
    p = parse_line(p, &bi4, &bo4);

    total_in += bi1 + bi2 + bi3 + bi4;
    total_out += bo1 + bo2 + bo3 + bo4;
}
```

Reduces loop control overhead and enables better instruction scheduling.

**Result:** ~824ms for 1GB. Modest improvement over c_optimized.

---

### Category 6: Parallelization

#### Multi-threaded (`c_threaded`)
Split file into chunks and process in parallel:

```c
void* worker(void* arg) {
    // Each thread processes its chunk
    while (p < end) {
        p = parse_uint64(p, &bytes_in);
        // ...
        sum_in += bytes_in;
    }
    data->sum_in = sum_in;
}

// Main: split file into NUM_THREADS chunks
for (int i = 0; i < NUM_THREADS; i++) {
    thread_data[i].start = data + i * chunk_size;
    // Adjust to line boundaries...
    pthread_create(&threads[i], NULL, worker, &thread_data[i]);
}
```

The task is embarrassingly parallel - each line is independent. The only complexity is aligning chunk boundaries to line endings.

**Result:** ~314ms for 1GB (3.2 GB/s). 3.3x speedup with 4 threads! **Fastest implementation.**

---

### Category 7: SIMD and Assembly

#### SSE2 Delimiter Scan (`c_simd_scan`)
Use SIMD to scan 16 bytes at once for delimiters:

```c
__m128i space_vec = _mm_set1_epi8(' ');
__m128i newline_vec = _mm_set1_epi8('\n');

while (p + 16 <= end) {
    __m128i chunk = _mm_load_si128((const __m128i*)p);
    __m128i cmp = _mm_or_si128(
        _mm_cmpeq_epi8(chunk, space_vec),
        _mm_cmpeq_epi8(chunk, newline_vec)
    );
    int mask = _mm_movemask_epi8(cmp);
    if (mask) {
        return p + __builtin_ctz(mask);  // Position of first delimiter
    }
    p += 16;
}
```

Scans 16 bytes in parallel to find the next space or newline.

**Result:** ~810ms for 1GB. Faster than scalar, but number parsing is still byte-by-byte.

---

#### Hand-written Assembly (`c_asm_scalar`, `c_asm_simd`)
x86-64 assembly with manual register allocation:

```asm
.Lparse_in:
    movzbl  (%r8), %ebx      # Load byte
    inc     %r8              # Advance pointer
    cmp     $' ', %bl        # Check for space
    je      .Ladd_in
    sub     $'0', %bl        # ASCII to digit
    imul    $10, %rax        # val *= 10
    add     %rbx, %rax       # val += digit
    jmp     .Lparse_in
```

Two versions were attempted:
- **c_asm_scalar:** Hand-tuned register allocation, same algorithm as C
- **c_asm_simd:** Attempted AVX2 vectorization, but decimal parsing is inherently serial (variable-length numbers), so it ended up similar to scalar

**Result:**
- c_asm_scalar: ~1,294ms (0.79 GB/s)
- c_asm_simd: ~1,241ms (0.82 GB/s)

Both **slower than gcc -O3**! Modern compilers are excellent at this kind of code. The SIMD version couldn't truly vectorize the number parsing.

---

### Category 8: Clever Ideas That Backfired

#### Branchless Parsing (`c_branchless`)
Attempt to eliminate branches using arithmetic:

```c
#define DIGIT_STEP(p, val) do { \
    int d = *p - '0'; \
    int valid = (unsigned)d < 10; \
    val = val * (valid ? 10 : 1) + (valid ? d : 0); \
    p += valid; \
} while(0)

// Unroll 8 times
DIGIT_STEP(p, val);
DIGIT_STEP(p, val);
// ... 6 more times
```

**Theory:** Avoid branch mispredictions by using arithmetic to conditionally update.

**Reality:** ~3,275ms for 1GB. **3x SLOWER!** Modern branch predictors are excellent at predicting digit loops (they almost always continue). The arithmetic overhead far exceeds misprediction costs.

---

#### Lookup Table (`c_lookup`)
Precompute digit_value[position][digit] to avoid multiplication:

```c
// Precomputed: digit_value[pos][d] = d * 10^pos
static uint64_t digit_value[16][10];

// Parse by looking up values
for (int i = 0; i < len; i++) {
    int digit = str[len - 1 - i] - '0';
    val += digit_value[i][digit];
}
```

**Theory:** Replace multiplication with table lookup.

**Reality:** ~1,004ms for 1GB. No improvement. The table access causes cache misses, and `val * 10 + d` is just one multiply-add instruction on modern CPUs.

---

#### Nullify Delimiters (`c_nullify`)
Two-pass approach: first replace delimiters with nulls, then parse:

```c
// Pass 1: Nullify
for (size_t i = 0; i < file_size; i++) {
    if (data[i] == ' ' || data[i] == '\n')
        data[i] = '\0';
}

// Pass 2: Parse null-terminated strings
while (p < end) {
    uint64_t val = strtoul(p, NULL, 10);
    // ...
}
```

**Theory:** Simplify parsing by pre-processing delimiters.

**Reality:** ~3,875ms for 1GB. **Terrible!** Two passes over the data doubles memory bandwidth. Plus `strtoul` has its own overhead.

---

#### Word-wise Accumulation (`c_word_accum`)
Process 8 digits at once using bit manipulation:

```c
static inline int all_digits(uint64_t word) {
    uint64_t adjusted = word - 0x3030303030303030ULL; // Subtract '0'
    return (adjusted & 0xF0F0F0F0F0F0F0F0ULL) == 0;
}

while (p + 8 <= end && all_digits(*(uint64_t*)p)) {
    val = val * 100000000ULL + convert_8_digits(*(uint64_t*)p);
    p += 8;
}
```

**Theory:** Batch-convert 8 ASCII digits to a number.

**Reality:** ~1,052ms for 1GB. No improvement. Numbers are variable-length (1-8 digits typically), so we rarely get to use the 8-digit fast path. The checking overhead exceeds the savings.

---

#### SWAR Delimiter Finding (`c_swar`)
SWAR (SIMD Within A Register) - process 8 bytes at once using bit tricks:

```c
#define ONES  0x0101010101010101ULL
#define HIGHS 0x8080808080808080ULL

// Detect if any byte in word equals zero
static inline uint64_t has_zero(uint64_t v) {
    return (v - ONES) & ~v & HIGHS;
}

// Find space or newline: XOR with broadcast byte, detect zeros
static inline uint64_t has_byte(uint64_t word, unsigned char c) {
    return has_zero(word ^ (ONES * c));
}
```

**Theory:** Find delimiters 8 bytes at a time without SIMD instructions.

**Reality:** Similar to c_mmap (~756ms). The technique works, but:
1. Number parsing is still byte-by-byte (variable length)
2. SSE2 (`c_simd_scan`) does 16 bytes at once and is simpler
3. The delimiter finding isn't the bottleneck - digit accumulation is

SWAR is elegant but SSE2 is more practical on modern x86.

---

## CSV Schema

The benchmark results are stored in `results/benchmark.csv`:

| Column | Type | Description |
|--------|------|-------------|
| `implementation` | string | Name of the implementation |
| `file` | string | Test file name (e.g., "test_1gb.txt") |
| `file_size_mb` | float | File size in megabytes |
| `iteration` | int | Iteration number (1-5) |
| `time_ms` | float | Execution time in milliseconds |
| `bytes_in` | int | Sum of bytes_in column (for verification) |
| `bytes_out` | int | Sum of bytes_out column (for verification) |
| `correct` | bool | Whether the result matched expected checksums |

---

## Final Performance Ranking (1GB file)

| Rank | Implementation | Time | Throughput | Key Technique |
|------|----------------|------|------------|---------------|
| 1 | c_threaded | 314ms | 3.26 GB/s | 4 threads + mmap |
| 2 | c_mmap | 756ms | 1.35 GB/s | mmap + MADV_SEQUENTIAL |
| 3 | c_simd_scan | 810ms | 1.26 GB/s | SSE2 delimiter scan |
| 4 | c_unrolled | 824ms | 1.24 GB/s | 4x loop unrolling |
| 5 | c_lookup | 1,004ms | 1.02 GB/s | lookup table (no win) |
| 6 | c_statemachine | 1,041ms | 0.98 GB/s | byte-by-byte state machine |
| 7 | c_optimized | 1,044ms | 0.98 GB/s | fread + manual parse |
| 8 | c_word_accum | 1,052ms | 0.97 GB/s | 8-digit batching (no win) |
| 9 | c_asm_simd | 1,241ms | 0.82 GB/s | hand-written AVX2 |
| 10 | c_asm_scalar | 1,294ms | 0.79 GB/s | hand-written x86-64 |
| 11 | c_branchless | 3,275ms | 0.31 GB/s | **backfired** |
| 12 | c_nullify | 3,875ms | 0.26 GB/s | **backfired** |
| 13 | cpp | 6,859ms | 0.15 GB/s | C++ with C-style I/O |
| 14 | c_naive | 7,324ms | 0.14 GB/s | fscanf overhead |
| 15 | c_pgo | 8,791ms | 0.12 GB/s | PGO didn't help |
| 16 | java | 10,211ms | 0.10 GB/s | JIT + String overhead |
| 17 | python | 21,348ms | 0.05 GB/s | interpreter overhead |
| 18 | awk | 32,868ms | 0.03 GB/s | text processing overhead |

---

## Key Lessons Learned

### What Works:
1. **Parallelization** - Embarrassingly parallel tasks scale well
2. **mmap > fread** - Zero-copy I/O wins for sequential reads
3. **Manual parsing** - Avoid scanf/sscanf entirely
4. **Simple is fast** - `val = val * 10 + (c - '0')` is hard to beat

### What Doesn't Work:
1. **Branchless techniques** - Modern branch predictors are excellent
2. **Lookup tables** - Cache misses hurt more than multiplication
3. **Multi-pass algorithms** - Memory bandwidth is precious
4. **Hand-written assembly** - Compilers are really good now
5. **Clever batching** - Variable-length data defeats fixed-size tricks

### The 68x Journey:
- Python (baseline): 21,348ms
- Add manual parsing: → c_optimized: 1,044ms (20x faster)
- Switch to mmap: → c_mmap: 756ms (28x faster)
- Add threading: → c_threaded: 314ms (**68x faster**)

---

## Running the Experiment

```bash
make generate    # Create test data files
make build       # Compile all implementations
make build-pgo   # Build PGO-optimized version
make benchmark   # Run all benchmarks
make report      # Generate charts and summary
```
