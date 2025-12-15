/*
 * Bare mmap - no hints, no MAP_POPULATE
 * Test if the hints actually help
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

    /* Just mmap - no hints */
    char *data = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (data == MAP_FAILED) { perror("mmap"); close(fd); return 1; }

    uint64_t total_in = 0;
    uint64_t total_out = 0;

    const char *p = data;
    const char *end = data + file_size;

    while (p < end) {
        uint64_t n = 0;
        while (*p >= '0' && *p <= '9') n = n * 10 + (*p++ - '0');
        total_in += n;
        p++;

        n = 0;
        while (*p >= '0' && *p <= '9') n = n * 10 + (*p++ - '0');
        total_out += n;
        p++;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
