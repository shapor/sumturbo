/*
 * C Optimized - Memory Mapped I/O
 * Uses mmap instead of fread for zero-copy file access
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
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
    if (fstat(fd, &st) < 0) {
        perror("fstat");
        close(fd);
        return 1;
    }
    size_t file_size = st.st_size;

    char *data = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (data == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    /* Advise kernel about sequential access pattern */
    madvise(data, file_size, MADV_SEQUENTIAL | MADV_WILLNEED);

    uint64_t total_in = 0;
    uint64_t total_out = 0;

    const char *p = data;
    const char *end = data + file_size;

    while (p < end) {
        uint64_t bytes_in, bytes_out;
        p = parse_uint64(p, &bytes_in);
        p++; /* skip space */
        p = parse_uint64(p, &bytes_out);
        p++; /* skip newline */

        total_in += bytes_in;
        total_out += bytes_out;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
