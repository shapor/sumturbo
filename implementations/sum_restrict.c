/*
 * Use restrict pointers and compiler hints
 * Help the compiler optimize better
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#define likely(x)   __builtin_expect(!!(x), 1)
#define unlikely(x) __builtin_expect(!!(x), 0)

static inline const char* __attribute__((always_inline))
parse_uint64_fast(const char* restrict p, uint64_t* restrict out) {
    uint64_t val = 0;
    unsigned char c;

    /* First digit - always present */
    c = *p - '0';
    if (likely(c <= 9)) {
        val = c;
        p++;
    } else {
        *out = 0;
        return p;
    }

    /* Remaining digits */
    while (1) {
        c = *p - '0';
        if (likely(c <= 9)) {
            val = val * 10 + c;
            p++;
        } else {
            break;
        }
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
    if (fd < 0) { perror("open"); return 1; }

    struct stat st;
    fstat(fd, &st);
    size_t file_size = st.st_size;

    char* restrict data = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE | MAP_POPULATE, fd, 0);
    if (data == MAP_FAILED) { perror("mmap"); close(fd); return 1; }

    madvise(data, file_size, MADV_SEQUENTIAL | MADV_WILLNEED);

    uint64_t total_in = 0;
    uint64_t total_out = 0;

    const char* restrict p = data;
    const char* restrict end = data + file_size;

    while (likely(p < end)) {
        uint64_t bytes_in, bytes_out;

        p = parse_uint64_fast(p, &bytes_in);
        p++;  /* skip space */
        p = parse_uint64_fast(p, &bytes_out);
        p++;  /* skip newline */

        total_in += bytes_in;
        total_out += bytes_out;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
