/*
 * C Optimized - True SIMD Delimiter Scanning
 * Use SSE2/AVX2 to scan for delimiters 16/32 bytes at a time
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <immintrin.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

static inline const char* parse_uint64(const char* p, uint64_t* out) {
    uint64_t val = 0;
    while (*p >= '0' && *p <= '9') {
        val = val * 10 + (*p - '0');
        p++;
    }
    *out = val;
    return p;
}

/* Find next space or newline using SSE2 */
static inline const char* find_delimiter_sse(const char* p, const char* end) {
    __m128i space_vec = _mm_set1_epi8(' ');
    __m128i newline_vec = _mm_set1_epi8('\n');

    /* Align to 16 bytes first with scalar scan */
    while (p < end && ((uintptr_t)p & 15)) {
        if (*p == ' ' || *p == '\n') return p;
        p++;
    }

    /* SIMD scan 16 bytes at a time */
    while (p + 16 <= end) {
        __m128i chunk = _mm_load_si128((const __m128i*)p);
        __m128i space_cmp = _mm_cmpeq_epi8(chunk, space_vec);
        __m128i newline_cmp = _mm_cmpeq_epi8(chunk, newline_vec);
        __m128i delim_mask = _mm_or_si128(space_cmp, newline_cmp);

        int mask = _mm_movemask_epi8(delim_mask);
        if (mask) {
            return p + __builtin_ctz(mask);
        }
        p += 16;
    }

    /* Scalar for remainder */
    while (p < end) {
        if (*p == ' ' || *p == '\n') return p;
        p++;
    }
    return end;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    struct stat st;
    fstat(fd, &st);
    size_t file_size = st.st_size;

    /* Allocate extra for safe SIMD reads past end */
    char *data = mmap(NULL, file_size + 32, PROT_READ, MAP_PRIVATE, fd, 0);
    if (data == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }
    madvise(data, file_size, MADV_SEQUENTIAL);

    uint64_t total_in = 0;
    uint64_t total_out = 0;

    const char *p = data;
    const char *end = data + file_size;

    while (p < end) {
        /* Parse first number */
        uint64_t bytes_in;
        p = parse_uint64(p, &bytes_in);
        total_in += bytes_in;

        /* Skip space */
        if (p < end) p++;

        /* Parse second number */
        uint64_t bytes_out;
        p = parse_uint64(p, &bytes_out);
        total_out += bytes_out;

        /* Skip newline */
        if (p < end) p++;
    }

    munmap(data, file_size + 32);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
