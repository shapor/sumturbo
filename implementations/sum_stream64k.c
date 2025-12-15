/*
 * Streaming with 64KB buffer - balance of memory and performance
 * This is closer to what 2004 code would have used
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

#define BUFFER_SIZE (64 * 1024)  /* 64KB - reasonable for 2004 */

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) { perror("open"); return 1; }

    posix_fadvise(fd, 0, 0, POSIX_FADV_SEQUENTIAL);

    char *buffer = malloc(BUFFER_SIZE);
    if (!buffer) { perror("malloc"); close(fd); return 1; }

    uint64_t total_in = 0;
    uint64_t total_out = 0;
    uint64_t current_num = 0;
    int parsing_second = 0;

    ssize_t bytes_read;
    while ((bytes_read = read(fd, buffer, BUFFER_SIZE)) > 0) {
        const char *p = buffer;
        const char *end = buffer + bytes_read;

        while (p < end) {
            unsigned char c = *p++;
            unsigned int d = c - '0';

            if (d <= 9) {
                current_num = current_num * 10 + d;
            } else if (c == ' ') {
                total_in += current_num;
                current_num = 0;
                parsing_second = 1;
            } else if (c == '\n') {
                total_out += current_num;
                current_num = 0;
                parsing_second = 0;
            }
        }
    }

    free(buffer);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
