/*
 * C Optimized - Loop Unrolling
 * Process 4 lines at a time to reduce loop overhead
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define BUFFER_SIZE (4 * 1024 * 1024)  /* 4MB buffer */

static inline const char* parse_uint64(const char* p, uint64_t* out) {
    uint64_t val = 0;
    while (*p >= '0' && *p <= '9') {
        val = val * 10 + (*p - '0');
        p++;
    }
    *out = val;
    return p;
}

static inline const char* parse_line(const char* p, uint64_t* in, uint64_t* out) {
    p = parse_uint64(p, in);
    p++; /* skip space */
    p = parse_uint64(p, out);
    p++; /* skip newline */
    return p;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    FILE *fp = fopen(argv[1], "r");
    if (!fp) {
        perror("fopen");
        return 1;
    }

    char *buffer = malloc(BUFFER_SIZE + 64);  /* Extra space for safety */
    if (!buffer) {
        perror("malloc");
        fclose(fp);
        return 1;
    }

    uint64_t total_in = 0;
    uint64_t total_out = 0;

    char partial[64] = {0};
    size_t partial_len = 0;

    size_t bytes_read;
    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, fp)) > 0) {
        buffer[bytes_read] = '\0';

        const char *p = buffer;
        const char *end = buffer + bytes_read;

        /* Handle partial line from previous buffer */
        if (partial_len > 0) {
            const char *nl = memchr(p, '\n', end - p);
            if (nl) {
                size_t remaining = nl - p;
                memcpy(partial + partial_len, p, remaining);
                partial[partial_len + remaining] = '\0';

                uint64_t bi, bo;
                parse_line(partial, &bi, &bo);
                total_in += bi;
                total_out += bo;

                p = nl + 1;
                partial_len = 0;
            } else {
                memcpy(partial + partial_len, p, bytes_read);
                partial_len += bytes_read;
                continue;
            }
        }

        /* Count newlines to know how many complete lines we have */
        /* Process 4 lines at a time (unrolled) */
        while (p < end - 256) {  /* Leave room for 4 max-length lines */
            uint64_t bi1, bo1, bi2, bo2, bi3, bo3, bi4, bo4;

            p = parse_line(p, &bi1, &bo1);
            p = parse_line(p, &bi2, &bo2);
            p = parse_line(p, &bi3, &bo3);
            p = parse_line(p, &bi4, &bo4);

            total_in += bi1 + bi2 + bi3 + bi4;
            total_out += bo1 + bo2 + bo3 + bo4;
        }

        /* Handle remaining lines one at a time */
        while (p < end) {
            const char *nl = memchr(p, '\n', end - p);
            if (!nl) {
                partial_len = end - p;
                memcpy(partial, p, partial_len);
                break;
            }

            uint64_t bi, bo;
            p = parse_line(p, &bi, &bo);
            total_in += bi;
            total_out += bo;
        }
    }

    free(buffer);
    fclose(fp);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
