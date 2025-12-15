/*
 * Two accumulators to break dependency chains
 * Process two lines at once with independent accumulators
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

static inline const char* parse_line(const char* p, uint64_t* in, uint64_t* out) {
    uint64_t v1 = 0;
    while (*p >= '0' && *p <= '9') {
        v1 = v1 * 10 + (*p - '0');
        p++;
    }
    *in = v1;
    p++;  /* skip space */

    uint64_t v2 = 0;
    while (*p >= '0' && *p <= '9') {
        v2 = v2 * 10 + (*p - '0');
        p++;
    }
    *out = v2;
    p++;  /* skip newline */

    return p;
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

    /* Two independent accumulators */
    uint64_t total_in_a = 0, total_out_a = 0;
    uint64_t total_in_b = 0, total_out_b = 0;

    const char *p = data;
    const char *end = data + file_size;

    /* Process two lines at a time */
    while (p < end - 64) {  /* Leave room for 2 lines */
        uint64_t in1, out1, in2, out2;

        p = parse_line(p, &in1, &out1);
        p = parse_line(p, &in2, &out2);

        /* Independent additions - can execute in parallel */
        total_in_a += in1;
        total_out_a += out1;
        total_in_b += in2;
        total_out_b += out2;
    }

    /* Handle remaining lines */
    while (p < end) {
        uint64_t in, out;
        p = parse_line(p, &in, &out);
        total_in_a += in;
        total_out_a += out;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in_a + total_in_b, total_out_a + total_out_b);
    return 0;
}
