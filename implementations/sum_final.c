/*
 * Final optimized version - combining all winning techniques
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

    const unsigned char* restrict data = mmap(NULL, file_size, PROT_READ,
                                               MAP_PRIVATE | MAP_POPULATE, fd, 0);
    if (data == MAP_FAILED) { perror("mmap"); close(fd); return 1; }

    madvise((void*)data, file_size, MADV_SEQUENTIAL | MADV_WILLNEED);

    register uint64_t total_in = 0;
    register uint64_t total_out = 0;

    const unsigned char* restrict p = data;
    const unsigned char* const end = data + file_size;

    while (likely(p < end)) {
        register uint64_t n1 = 0;
        register unsigned int d;

        /* Parse first number - unrolled for common case (1-8 digits) */
        d = *p - '0'; if (likely(d <= 9)) { n1 = d; p++; } else goto add1;
        d = *p - '0'; if (likely(d <= 9)) { n1 = n1 * 10 + d; p++; } else goto add1;
        d = *p - '0'; if (likely(d <= 9)) { n1 = n1 * 10 + d; p++; } else goto add1;
        d = *p - '0'; if (likely(d <= 9)) { n1 = n1 * 10 + d; p++; } else goto add1;
        d = *p - '0'; if (likely(d <= 9)) { n1 = n1 * 10 + d; p++; } else goto add1;
        d = *p - '0'; if (likely(d <= 9)) { n1 = n1 * 10 + d; p++; } else goto add1;
        d = *p - '0'; if (likely(d <= 9)) { n1 = n1 * 10 + d; p++; } else goto add1;
        d = *p - '0'; if (likely(d <= 9)) { n1 = n1 * 10 + d; p++; } else goto add1;
        /* Rare: more than 8 digits */
        while ((d = *p - '0') <= 9) { n1 = n1 * 10 + d; p++; }

add1:
        total_in += n1;
        p++;  /* skip space */

        register uint64_t n2 = 0;
        d = *p - '0'; if (likely(d <= 9)) { n2 = d; p++; } else goto add2;
        d = *p - '0'; if (likely(d <= 9)) { n2 = n2 * 10 + d; p++; } else goto add2;
        d = *p - '0'; if (likely(d <= 9)) { n2 = n2 * 10 + d; p++; } else goto add2;
        d = *p - '0'; if (likely(d <= 9)) { n2 = n2 * 10 + d; p++; } else goto add2;
        d = *p - '0'; if (likely(d <= 9)) { n2 = n2 * 10 + d; p++; } else goto add2;
        d = *p - '0'; if (likely(d <= 9)) { n2 = n2 * 10 + d; p++; } else goto add2;
        d = *p - '0'; if (likely(d <= 9)) { n2 = n2 * 10 + d; p++; } else goto add2;
        d = *p - '0'; if (likely(d <= 9)) { n2 = n2 * 10 + d; p++; } else goto add2;
        while ((d = *p - '0') <= 9) { n2 = n2 * 10 + d; p++; }

add2:
        total_out += n2;
        p++;  /* skip newline */
    }

    munmap((void*)data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
