/*
 * C Optimized - Nullify Delimiters
 * Replace spaces and newlines with nulls, then use atol() on segments
 * Uses MAP_PRIVATE so modifications don't affect the file
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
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
    if (fd < 0) {
        perror("open");
        return 1;
    }

    struct stat st;
    fstat(fd, &st);
    size_t file_size = st.st_size;

    /* MAP_PRIVATE allows us to modify the mapping without affecting the file */
    char *data = mmap(NULL, file_size, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
    if (data == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    uint64_t total_in = 0;
    uint64_t total_out = 0;

    /* First pass: nullify all delimiters */
    for (size_t i = 0; i < file_size; i++) {
        if (data[i] == ' ' || data[i] == '\n') {
            data[i] = '\0';
        }
    }

    /* Second pass: parse null-terminated numbers */
    char *p = data;
    char *end = data + file_size;
    int is_first = 1;

    while (p < end) {
        if (*p == '\0') {
            p++;
            continue;
        }

        /* atol stops at null terminator */
        uint64_t val = strtoul(p, NULL, 10);

        if (is_first) {
            total_in += val;
        } else {
            total_out += val;
        }
        is_first = !is_first;

        /* Skip to next null */
        while (p < end && *p != '\0') p++;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
