/*
 * fread with huge buffer (64MB) to minimize syscalls
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define BUFFER_SIZE (64 * 1024 * 1024)  /* 64MB buffer */

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    FILE *fp = fopen(argv[1], "r");
    if (!fp) { perror("fopen"); return 1; }

    char *buffer = malloc(BUFFER_SIZE);
    if (!buffer) { perror("malloc"); fclose(fp); return 1; }

    uint64_t total_in = 0;
    uint64_t total_out = 0;

    char partial[64] = {0};
    size_t partial_len = 0;

    size_t bytes_read;
    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, fp)) > 0) {
        const char *p = buffer;
        const char *end = buffer + bytes_read;

        if (partial_len > 0) {
            const char *nl = memchr(p, '\n', end - p);
            if (nl) {
                memcpy(partial + partial_len, p, nl - p);
                partial[partial_len + (nl - p)] = '\0';

                const char *pp = partial;
                uint64_t n = 0;
                while (*pp >= '0' && *pp <= '9') n = n * 10 + (*pp++ - '0');
                total_in += n;
                pp++;
                n = 0;
                while (*pp >= '0' && *pp <= '9') n = n * 10 + (*pp++ - '0');
                total_out += n;

                p = nl + 1;
                partial_len = 0;
            } else {
                memcpy(partial + partial_len, p, bytes_read);
                partial_len += bytes_read;
                continue;
            }
        }

        while (p < end) {
            const char *nl = memchr(p, '\n', end - p);
            if (!nl) {
                partial_len = end - p;
                memcpy(partial, p, partial_len);
                break;
            }

            uint64_t n = 0;
            while (*p >= '0' && *p <= '9') n = n * 10 + (*p++ - '0');
            total_in += n;
            p++;
            n = 0;
            while (*p >= '0' && *p <= '9') n = n * 10 + (*p++ - '0');
            total_out += n;
            p++;
        }
    }

    free(buffer);
    fclose(fp);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
