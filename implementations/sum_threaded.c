/*
 * C Optimized - Multi-threaded
 * Parallel parsing using pthreads
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#define NUM_THREADS 4

typedef struct {
    const char *start;
    const char *end;
    uint64_t sum_in;
    uint64_t sum_out;
} thread_data_t;

static inline const char* parse_uint64(const char* p, uint64_t* out) {
    uint64_t val = 0;
    while (*p >= '0' && *p <= '9') {
        val = val * 10 + (*p - '0');
        p++;
    }
    *out = val;
    return p;
}

void* worker(void* arg) {
    thread_data_t *data = (thread_data_t*)arg;
    const char *p = data->start;
    const char *end = data->end;

    uint64_t sum_in = 0;
    uint64_t sum_out = 0;

    /* Skip to start of next line if we're in the middle of one */
    if (p > data->start) {
        while (p < end && *(p-1) != '\n') p++;
    }

    while (p < end) {
        uint64_t bytes_in, bytes_out;
        p = parse_uint64(p, &bytes_in);
        if (p >= end) break;
        p++; /* skip space */
        p = parse_uint64(p, &bytes_out);
        if (p >= end) break;
        p++; /* skip newline */

        sum_in += bytes_in;
        sum_out += bytes_out;
    }

    data->sum_in = sum_in;
    data->sum_out = sum_out;
    return NULL;
}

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

    char *data = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (data == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    madvise(data, file_size, MADV_SEQUENTIAL);

    /* For small files, just use single thread */
    if (file_size < 1024 * 1024) {
        uint64_t total_in = 0, total_out = 0;
        const char *p = data;
        const char *end = data + file_size;

        while (p < end) {
            uint64_t bi, bo;
            p = parse_uint64(p, &bi);
            p++;
            p = parse_uint64(p, &bo);
            p++;
            total_in += bi;
            total_out += bo;
        }

        printf("%lu %lu\n", total_in, total_out);
        munmap(data, file_size);
        close(fd);
        return 0;
    }

    /* Split file into chunks for threads */
    pthread_t threads[NUM_THREADS];
    thread_data_t thread_data[NUM_THREADS];
    size_t chunk_size = file_size / NUM_THREADS;

    for (int i = 0; i < NUM_THREADS; i++) {
        thread_data[i].start = data + i * chunk_size;
        thread_data[i].end = (i == NUM_THREADS - 1) ? data + file_size : data + (i + 1) * chunk_size;

        /* Adjust end to line boundary (will be handled by next thread) */
        if (i < NUM_THREADS - 1) {
            const char *p = thread_data[i].end;
            while (p < data + file_size && *p != '\n') p++;
            if (p < data + file_size) p++;  /* include newline */
            thread_data[i].end = p;
            thread_data[i+1].start = p;  /* Next thread starts here */
        }
    }

    /* Fix start positions after adjusting ends */
    for (int i = 1; i < NUM_THREADS; i++) {
        thread_data[i].start = thread_data[i-1].end;
    }

    /* Launch threads */
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_create(&threads[i], NULL, worker, &thread_data[i]);
    }

    /* Wait and sum results */
    uint64_t total_in = 0, total_out = 0;
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
        total_in += thread_data[i].sum_in;
        total_out += thread_data[i].sum_out;
    }

    munmap(data, file_size);
    close(fd);

    printf("%lu %lu\n", total_in, total_out);
    return 0;
}
