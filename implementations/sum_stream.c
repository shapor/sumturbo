/*
 * Streaming with small buffer - memory efficient
 * Only uses ~4KB of RAM regardless of file size
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

#define BUFFER_SIZE 4096  /* One page - cache friendly */

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) { perror("open"); return 1; }

    /* Use posix_fadvise for sequential hint without mmap */
    posix_fadvise(fd, 0, 0, POSIX_FADV_SEQUENTIAL);

    char buffer[BUFFER_SIZE];
    uint64_t total_in = 0;
    uint64_t total_out = 0;

    /* State for partial numbers across buffer boundaries */
    uint64_t current_num = 0;
    int in_first = 1;  /* 1 = parsing first number, 0 = parsing second */
    int have_partial = 0;

    ssize_t bytes_read;
    while ((bytes_read = read(fd, buffer, BUFFER_SIZE)) > 0) {
        const char *p = buffer;
        const char *end = buffer + bytes_read;

        while (p < end) {
            char c = *p++;

            if (c >= '0' && c <= '9') {
                current_num = current_num * 10 + (c - '0');
                have_partial = 1;
            } else if (c == ' ') {
                if (have_partial) {
                    total_in += current_num;
                    current_num = 0;
                    have_partial = 0;
                    in_first = 0;
                }
            } else if (c == '\n') {
                if (have_partial) {
                    total_out += current_num;
                    current_num = 0;
                    have_partial = 0;
                    in_first = 1;
                }
            }
        }
    }

    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
