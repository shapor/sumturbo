/*
 * Batch processing - find multiple newlines first, then parse
 * Separates scanning from parsing for better cache usage
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <immintrin.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#define BATCH_SIZE 32

static inline uint64_t parse_number_until(const char* p, const char* end) {
    uint64_t val = 0;
    while (p < end && *p >= '0' && *p <= '9') {
        val = val * 10 + (*p - '0');
        p++;
    }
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

    __m128i space_vec = _mm_set1_epi8(' ');
    __m128i newline_vec = _mm_set1_epi8('\n');

    /* Process in batches */
    while (p < end) {
        const char *line_start = p;

        /* Find space */
        const char *space_pos = p;
        while (space_pos < end && *space_pos != ' ') space_pos++;

        /* Find newline */
        const char *newline_pos = space_pos + 1;
        while (newline_pos < end && *newline_pos != '\n') newline_pos++;

        /* Parse numbers */
        uint64_t n1 = parse_number_until(line_start, space_pos);
        uint64_t n2 = parse_number_until(space_pos + 1, newline_pos);

        total_in += n1;
        total_out += n2;

        p = newline_pos + 1;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
