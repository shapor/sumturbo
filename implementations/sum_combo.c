/*
 * Combo: mmap + SSE2 delimiter scanning + manual digit parsing
 * Best of both worlds
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <immintrin.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

/* Find next newline using SSE2, return pointer to it or end */
static inline const char* find_newline_sse(const char* p, const char* end) {
    __m128i newline_vec = _mm_set1_epi8('\n');

    /* SSE2 scan */
    while (p + 16 <= end) {
        __m128i chunk = _mm_loadu_si128((const __m128i*)p);
        __m128i cmp = _mm_cmpeq_epi8(chunk, newline_vec);
        int mask = _mm_movemask_epi8(cmp);
        if (mask) {
            return p + __builtin_ctz(mask);
        }
        p += 16;
    }

    /* Scalar remainder */
    while (p < end && *p != '\n') p++;
    return p;
}

/* Parse number - this is the hot path */
static inline uint64_t parse_number(const char** pp) {
    const char* p = *pp;
    uint64_t val = 0;

    /* Unroll first 8 digits (covers most numbers) */
    if (*p >= '0' && *p <= '9') { val = *p++ - '0'; } else goto done;
    if (*p >= '0' && *p <= '9') { val = val * 10 + (*p++ - '0'); } else goto done;
    if (*p >= '0' && *p <= '9') { val = val * 10 + (*p++ - '0'); } else goto done;
    if (*p >= '0' && *p <= '9') { val = val * 10 + (*p++ - '0'); } else goto done;
    if (*p >= '0' && *p <= '9') { val = val * 10 + (*p++ - '0'); } else goto done;
    if (*p >= '0' && *p <= '9') { val = val * 10 + (*p++ - '0'); } else goto done;
    if (*p >= '0' && *p <= '9') { val = val * 10 + (*p++ - '0'); } else goto done;
    if (*p >= '0' && *p <= '9') { val = val * 10 + (*p++ - '0'); } else goto done;

    /* Remaining digits */
    while (*p >= '0' && *p <= '9') {
        val = val * 10 + (*p++ - '0');
    }

done:
    *pp = p;
    return val;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) { perror("open"); return 1; }

    struct stat st;
    fstat(fd, &st);
    size_t file_size = st.st_size;

    char *data = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE | MAP_POPULATE, fd, 0);
    if (data == MAP_FAILED) { perror("mmap"); close(fd); return 1; }

    madvise(data, file_size, MADV_SEQUENTIAL | MADV_WILLNEED);

    uint64_t total_in = 0;
    uint64_t total_out = 0;

    const char *p = data;
    const char *end = data + file_size;

    while (p < end) {
        uint64_t n1 = parse_number(&p);
        p++;  /* skip space */
        uint64_t n2 = parse_number(&p);
        p++;  /* skip newline */

        total_in += n1;
        total_out += n2;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
