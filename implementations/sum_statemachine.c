/*
 * C Optimized - State Machine
 * Classic byte-by-byte state machine with tight loop
 * Minimal branching, predictable state transitions
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

enum { STATE_NUM1, STATE_NUM2 };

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

    const unsigned char *data = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (data == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }
    madvise((void*)data, file_size, MADV_SEQUENTIAL);

    uint64_t total_in = 0;
    uint64_t total_out = 0;
    uint64_t current = 0;
    int state = STATE_NUM1;

    const unsigned char *p = data;
    const unsigned char *end = data + file_size;

    /* Tight single-loop state machine */
    while (p < end) {
        unsigned char c = *p++;

        if (c >= '0' && c <= '9') {
            /* Accumulate digit */
            current = current * 10 + (c - '0');
        } else if (c == ' ') {
            /* End of first number */
            total_in += current;
            current = 0;
            state = STATE_NUM2;
        } else if (c == '\n') {
            /* End of second number */
            total_out += current;
            current = 0;
            state = STATE_NUM1;
        }
    }

    munmap((void*)data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
