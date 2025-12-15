/*
 * Micro-optimized: every cycle counts
 * - Minimize memory accesses
 * - Use unsigned char for faster comparisons
 * - Single accumulator variable per number
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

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

    unsigned char *data = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE | MAP_POPULATE, fd, 0);
    if (data == MAP_FAILED) { perror("mmap"); close(fd); return 1; }

    madvise(data, file_size, MADV_SEQUENTIAL | MADV_WILLNEED);

    register uint64_t total_in = 0;
    register uint64_t total_out = 0;

    register const unsigned char *p = data;
    const unsigned char *end = data + file_size;

    while (p < end) {
        register uint64_t n = 0;
        register unsigned int d;

        /* Parse first number */
        while ((d = *p - '0') <= 9) {
            n = n * 10 + d;
            p++;
        }
        total_in += n;
        p++;  /* skip space */

        /* Parse second number */
        n = 0;
        while ((d = *p - '0') <= 9) {
            n = n * 10 + d;
            p++;
        }
        total_out += n;
        p++;  /* skip newline */
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
