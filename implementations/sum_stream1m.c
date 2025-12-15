/*
 * Streaming with 1MB buffer - good performance, reasonable memory
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>

#define BUFFER_SIZE (1024 * 1024)  /* 1MB */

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

    ssize_t bytes_read;
    while ((bytes_read = read(fd, buffer, BUFFER_SIZE)) > 0) {
        const unsigned char *p = (const unsigned char *)buffer;
        const unsigned char *end = p + bytes_read;

        while (p < end) {
            unsigned int d = *p - '0';
            if (d <= 9) {
                current_num = current_num * 10 + d;
                p++;
            } else if (*p == ' ') {
                total_in += current_num;
                current_num = 0;
                p++;
            } else {  /* newline */
                total_out += current_num;
                current_num = 0;
                p++;
            }
        }
    }

    free(buffer);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
