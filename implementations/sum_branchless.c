/*
 * C Optimized - Branchless Parsing
 * Minimize branch mispredictions in the hot loop
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

/* Branchless digit check: returns digit value or 0 if not a digit */
static inline int is_digit(char c) {
    return (unsigned)(c - '0') < 10;
}

/* Parse number with minimal branches */
static inline const char* parse_uint64_branchless(const char* p, uint64_t* out) {
    uint64_t val = 0;

    /* Unroll first 8 digits (covers most numbers) */
    #define DIGIT_STEP(p, val) do { \
        int d = *p - '0'; \
        int valid = (unsigned)d < 10; \
        val = val * (valid ? 10 : 1) + (valid ? d : 0); \
        p += valid; \
    } while(0)

    /* Most numbers are 1-8 digits */
    DIGIT_STEP(p, val);
    DIGIT_STEP(p, val);
    DIGIT_STEP(p, val);
    DIGIT_STEP(p, val);
    DIGIT_STEP(p, val);
    DIGIT_STEP(p, val);
    DIGIT_STEP(p, val);
    DIGIT_STEP(p, val);

    /* Handle rare longer numbers with a loop */
    while (is_digit(*p)) {
        val = val * 10 + (*p - '0');
        p++;
    }

    *out = val;
    return p;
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

    char *data = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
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
        uint64_t bytes_in, bytes_out;
        p = parse_uint64_branchless(p, &bytes_in);
        p++; /* skip space */
        p = parse_uint64_branchless(p, &bytes_out);
        p++; /* skip newline */

        total_in += bytes_in;
        total_out += bytes_out;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
