/*
 * C Optimized - Lookup Table
 * Use precomputed lookup tables to avoid multiplications
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

/* Lookup tables for digit values at each position */
/* digit_value[pos][digit] = digit * 10^pos */
static uint64_t digit_value[16][10];

static void init_tables(void) {
    uint64_t mult = 1;
    for (int pos = 0; pos < 16; pos++) {
        for (int d = 0; d < 10; d++) {
            digit_value[pos][d] = d * mult;
        }
        mult *= 10;
    }
}

/* Parse with lookup - need to know length first */
static inline const char* parse_uint64_lookup(const char* p, uint64_t* out) {
    /* Find end of number */
    const char* start = p;
    while (*p >= '0' && *p <= '9') p++;
    int len = p - start;

    /* Sum using lookup table */
    uint64_t val = 0;
    for (int i = 0; i < len; i++) {
        int digit = start[len - 1 - i] - '0';
        val += digit_value[i][digit];
    }

    *out = val;
    return p;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    init_tables();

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
        p = parse_uint64_lookup(p, &bytes_in);
        p++; /* skip space */
        p = parse_uint64_lookup(p, &bytes_out);
        p++; /* skip newline */

        total_in += bytes_in;
        total_out += bytes_out;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
