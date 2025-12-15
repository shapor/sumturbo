/*
 * C + Assembly Driver
 * Calls assembly routines for the hot loop
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

/* Assembly function prototypes */
extern void sum_bytes_scalar(const char *data, size_t len, uint64_t *total_in, uint64_t *total_out);
extern void sum_bytes_simd(const char *data, size_t len, uint64_t *total_in, uint64_t *total_out);

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    /* Open file */
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    /* Get file size */
    struct stat st;
    if (fstat(fd, &st) < 0) {
        perror("fstat");
        close(fd);
        return 1;
    }
    size_t file_size = st.st_size;

    /* Memory map the file */
    char *data = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (data == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    /* Advise kernel about sequential access */
    madvise(data, file_size, MADV_SEQUENTIAL);

    uint64_t total_in = 0;
    uint64_t total_out = 0;

    /* Call the appropriate assembly routine */
#ifdef USE_SIMD_ASM
    sum_bytes_simd(data, file_size, &total_in, &total_out);
#else
    sum_bytes_scalar(data, file_size, &total_in, &total_out);
#endif

    /* Cleanup */
    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
