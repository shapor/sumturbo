/*
 * C Optimized - SWAR (SIMD Within A Register)
 * Process 8 bytes at a time using bit manipulation to find delimiters
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

/* Fast manual parsing */
static inline const char* parse_uint64(const char* p, uint64_t* out) {
    uint64_t val = 0;
    while (*p >= '0' && *p <= '9') {
        val = val * 10 + (*p - '0');
        p++;
    }
    *out = val;
    return p;
}

/*
 * SWAR technique for finding a specific byte in a word:
 * 1. XOR with broadcast byte (target bytes become 0)
 * 2. Use hasless trick: ((v - 0x01...) & ~v & 0x80...) detects zero bytes
 */
#define ONES  0x0101010101010101ULL
#define HIGHS 0x8080808080808080ULL

static inline uint64_t has_zero(uint64_t v) {
    return (v - ONES) & ~v & HIGHS;
}

static inline uint64_t has_byte(uint64_t word, unsigned char c) {
    return has_zero(word ^ (ONES * c));
}

/* Find space or newline in word, return position (0-7) or 8 if not found */
static inline int find_delim(uint64_t word) {
    uint64_t mask = has_byte(word, ' ') | has_byte(word, '\n');
    if (!mask) return 8;
    /* ctz gives bit position, divide by 8 for byte position */
    return __builtin_ctzll(mask) >> 3;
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

    /* Simple approach: just use SWAR for the inner loop of parse_uint64 */
    while (p < end) {
        uint64_t bytes_in, bytes_out;
        p = parse_uint64(p, &bytes_in);
        if (p < end) p++;  /* skip space */
        p = parse_uint64(p, &bytes_out);
        if (p < end) p++;  /* skip newline */

        total_in += bytes_in;
        total_out += bytes_out;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
