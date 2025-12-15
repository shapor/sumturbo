/*
 * C Optimized Implementation
 * - Manual integer parsing (no scanf overhead)
 * - Large buffer with fread()
 * - Minimal function calls in hot loop
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define BUFFER_SIZE (1024 * 1024)  /* 1MB buffer */

/* Fast inline integer parser - assumes valid input */
static inline const char* parse_uint64(const char* p, uint64_t* out) {
    uint64_t val = 0;
    while (*p >= '0' && *p <= '9') {
        val = val * 10 + (*p - '0');
        p++;
    }
    *out = val;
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

    /* Allocate buffer */
    char *buffer = malloc(BUFFER_SIZE + 1);
    if (!buffer) {
        perror("malloc");
        fclose(fp);
        return 1;
    }

    uint64_t total_in = 0;
    uint64_t total_out = 0;

    /* Handle partial lines across buffer boundaries */
    char partial[64] = {0};
    size_t partial_len = 0;

    size_t bytes_read;
    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, fp)) > 0) {
        buffer[bytes_read] = '\0';

        const char *p = buffer;
        const char *end = buffer + bytes_read;

        /* Handle partial line from previous buffer */
        if (partial_len > 0) {
            /* Find end of line in new buffer */
            const char *nl = memchr(p, '\n', end - p);
            if (nl) {
                size_t remaining = nl - p;
                if (partial_len + remaining < sizeof(partial) - 1) {
                    memcpy(partial + partial_len, p, remaining);
                    partial[partial_len + remaining] = '\0';

                    /* Parse the completed line */
                    uint64_t bytes_in, bytes_out;
                    const char *pp = parse_uint64(partial, &bytes_in);
                    pp++; /* skip space */
                    parse_uint64(pp, &bytes_out);
                    total_in += bytes_in;
                    total_out += bytes_out;
                }
                p = nl + 1;
                partial_len = 0;
            } else {
                /* Still no newline, append to partial */
                if (partial_len + bytes_read < sizeof(partial) - 1) {
                    memcpy(partial + partial_len, p, bytes_read);
                    partial_len += bytes_read;
                }
                continue;
            }
        }

        /* Process complete lines */
        while (p < end) {
            /* Find newline */
            const char *nl = memchr(p, '\n', end - p);
            if (!nl) {
                /* Save partial line for next iteration */
                partial_len = end - p;
                if (partial_len < sizeof(partial)) {
                    memcpy(partial, p, partial_len);
                }
                break;
            }

            /* Parse line: "<bytes_in> <bytes_out>" */
            uint64_t bytes_in, bytes_out;
            p = parse_uint64(p, &bytes_in);
            p++; /* skip space */
            p = parse_uint64(p, &bytes_out);
            p++; /* skip newline */

            total_in += bytes_in;
            total_out += bytes_out;
        }
    }

    free(buffer);
    fclose(fp);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
