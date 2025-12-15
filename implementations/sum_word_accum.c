/*
 * C Optimized - Word-wise Digit Accumulation
 *
 * Instead of byte-by-byte digit parsing, process multiple digits at once.
 * For a word containing ASCII digits, we can convert them in parallel:
 *
 * Example: "12345678" as bytes = 0x3132333435363738
 * Subtract '0' from each byte: 0x0102030405060708
 * Then combine using multiplication by powers of 10
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#define BROADCAST_ZERO 0x3030303030303030ULL  /* '0' = 0x30 */

/* Convert 8 ASCII digits to a number */
static inline uint64_t convert_8_digits(uint64_t word) {
    /* Subtract '0' from each byte */
    word -= BROADCAST_ZERO;

    /* Now we have 8 bytes each containing 0-9 */
    /* Combine pairs: (a*10+b) for adjacent bytes */
    /* This is complex, fall back to simple approach for now */

    const unsigned char *b = (const unsigned char *)&word;
    return b[0] * 10000000ULL +
           b[1] * 1000000ULL +
           b[2] * 100000ULL +
           b[3] * 10000ULL +
           b[4] * 1000ULL +
           b[5] * 100ULL +
           b[6] * 10ULL +
           b[7];
}

/* Check if all bytes are digits */
static inline int all_digits(uint64_t word) {
    uint64_t adjusted = word - BROADCAST_ZERO;
    /* Each byte should be 0-9, i.e., < 10 */
    /* Check if any byte has bit 4, 5, 6, or 7 set (would mean >= 16) */
    /* Or if subtracting caused underflow (high bit set) */
    uint64_t high_bits = adjusted & 0xF0F0F0F0F0F0F0F0ULL;
    return high_bits == 0;
}

static inline const char* parse_uint64(const char* p, const char* end, uint64_t* out) {
    uint64_t val = 0;

    /* Try to process 8 digits at once */
    while (p + 8 <= end) {
        uint64_t word = *(const uint64_t*)p;
        if (!all_digits(word)) break;

        /* Convert and accumulate */
        val = val * 100000000ULL + convert_8_digits(word);
        p += 8;
    }

    /* Handle remaining digits */
    while (p < end && *p >= '0' && *p <= '9') {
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

        p = parse_uint64(p, end, &bytes_in);
        if (p < end) p++;  /* skip space */

        p = parse_uint64(p, end, &bytes_out);
        if (p < end) p++;  /* skip newline */

        total_in += bytes_in;
        total_out += bytes_out;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
