/*
 * C PGO Implementation
 * Same as naive - compiled with Profile-Guided Optimization
 *
 * Build process:
 * 1. gcc -O3 -fprofile-generate -o sum_pgo_instr sum_pgo.c
 * 2. ./sum_pgo_instr test_data.txt   (generates .gcda profile)
 * 3. gcc -O3 -fprofile-use -o sum_pgo sum_pgo.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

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

    uint64_t total_in = 0;
    uint64_t total_out = 0;
    uint64_t bytes_in, bytes_out;

    while (fscanf(fp, "%lu %lu", &bytes_in, &bytes_out) == 2) {
        total_in += bytes_in;
        total_out += bytes_out;
    }

    fclose(fp);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
