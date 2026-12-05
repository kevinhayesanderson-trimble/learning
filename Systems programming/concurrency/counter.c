#include <stdatomic.h>
#include <stdio.h>
#include <pthread.h> // POSIX threads

#define EACH_COUNT 1000000000

volatile int counter = 0;
atomic_int atomic_counter = 0; // this is an atomic variable that will be used to protect the counter variable from concurrent access
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; // this is a mutex lock that will be used to protect the counter variable from concurrent access

void* thread_entry_atomic(void *arg){
    for (int i=0; i<EACH_COUNT; i++) {
        atomic_fetch_add(&atomic_counter, 1); // this is an atomic operation that increments the atomic_counter variable by 1
    }
    return NULL;
}

void* thread_entry(void *arg){
    for (int i=0; i<EACH_COUNT; i++) {
        pthread_mutex_lock(&lock); // lock the mutex before accessing the counter variable
        counter++;
        pthread_mutex_unlock(&lock); // unlock the mutex after accessing the counter variable
    }
    return NULL;
}

// This is a more efficient version of the thread_entry function that locks the mutex only once for the entire loop, 
// instead of locking and unlocking it for each increment. 
// This reduces the overhead of acquiring and releasing the lock, which can be significant when the loop runs many times.
void* thread_entry_serial_execution(void *arg){
    pthread_mutex_lock(&lock); 
    for (int i=0; i<EACH_COUNT; i++) {
        counter++;
    }
    pthread_mutex_unlock(&lock); 
    return NULL;
}

int main(){
    pthread_t p1, p2; // thread handles
    pthread_create(&p1, NULL, thread_entry_atomic, NULL); // this method creates a new os thread and calls the thread_entry function in that thread
    pthread_create(&p2, NULL, thread_entry_atomic, NULL);
    pthread_join(p1, NULL); // this method waits for the thread to finish and returns its exit status. here we don't care about the exit status, so we pass NULL
    pthread_join(p2, NULL);
    printf("Final count: %d (expected %d)\n", atomic_counter, 2*EACH_COUNT);
}

//2000000000
//1020575967
