#define _POSIX_C_SOURCE 199309L

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifndef EACH_COUNT
#define EACH_COUNT 10000000
#endif

#define THREAD_COUNT 2

static volatile int mutex_counter = 0;
static atomic_int atomic_counter = 0;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static void* increment_with_mutex(void *arg) {
    (void)arg;
    for (int i = 0; i < EACH_COUNT; i++) {
        pthread_mutex_lock(&lock);
        mutex_counter++;
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

static void* increment_atomically(void *arg) {
    (void)arg;
    for (int i = 0; i < EACH_COUNT; i++) {
        atomic_fetch_add_explicit(&atomic_counter, 1, memory_order_relaxed);
    }
    return NULL;
}

static void* increment_with_one_lock(void *arg) {
    (void)arg;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < EACH_COUNT; i++) {
        mutex_counter++;
    }
    pthread_mutex_unlock(&lock);
    return NULL;
}

static int run_benchmark(const char *name, void *(*worker)(void *), int use_atomic) {
    pthread_t threads[THREAD_COUNT];
    struct timespec start, end;
    const int expected = THREAD_COUNT * EACH_COUNT;

    mutex_counter = 0;
    atomic_store_explicit(&atomic_counter, 0, memory_order_relaxed);

    if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
        perror("clock_gettime");
        return 1;
    }

    int error = pthread_create(&threads[0], NULL, worker, NULL);
    if (error != 0) {
        fprintf(stderr, "pthread_create: %s\n", strerror(error));
        return 1;
    }
    error = pthread_create(&threads[1], NULL, worker, NULL);
    if (error != 0) {
        pthread_join(threads[0], NULL);
        fprintf(stderr, "pthread_create: %s\n", strerror(error));
        return 1;
    }

    for (int i = 0; i < THREAD_COUNT; i++) {
        error = pthread_join(threads[i], NULL);
        if (error != 0) {
            fprintf(stderr, "pthread_join: %s\n", strerror(error));
            return 1;
        }
    }

    if (clock_gettime(CLOCK_MONOTONIC, &end) != 0) {
        perror("clock_gettime");
        return 1;
    }

    int result = use_atomic
        ? atomic_load_explicit(&atomic_counter, memory_order_relaxed)
        : mutex_counter;
    double elapsed = (end.tv_sec - start.tv_sec)
        + (end.tv_nsec - start.tv_nsec) / 1000000000.0;

    printf("%-24s %.3f seconds  count: %d (expected %d)\n",
           name, elapsed, result, expected);
    return result != expected;
}

int main(void) {
    if (run_benchmark("mutex per increment", increment_with_mutex, 0)
        || run_benchmark("atomic per increment", increment_atomically, 1)
        || run_benchmark("mutex per loop", increment_with_one_lock, 0)) {
        return 1;
    }
    return 0;
}
