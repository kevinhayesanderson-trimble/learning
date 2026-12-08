#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef int job;
typedef struct JobQueue job_queue;

struct JobQueue {
  job *buffer;
  int capacity;
  int size; // number of current items (<= capacity)
  int wp;   // locations at which to write
  int rp;   // ... and read
  pthread_mutex_t lock;
  pthread_cond_t writeable;
  pthread_cond_t readable;
};

job_queue *JQ_init(int capacity) {
  job_queue *jq = malloc(sizeof(job_queue));
  jq->buffer = malloc(capacity * sizeof(job));
  jq->capacity = capacity;
  jq->size = 0;
  jq->wp = 0;
  jq->rp = 0;
  pthread_mutex_init(&jq->lock, NULL);
  pthread_cond_init(&jq->writeable, NULL);
  pthread_cond_init(&jq->readable, NULL);
  return jq;
}

void JQ_free(job_queue *jq) {
  pthread_cond_destroy(&jq->writeable);
  pthread_cond_destroy(&jq->readable);
  pthread_mutex_destroy(&jq->lock);
  free(jq->buffer);
  free(jq);
}

void JQ_add(job_queue *jq, job item) {
  pthread_mutex_lock(&jq->lock);
  while (jq->size == jq->capacity)
    pthread_cond_wait(&jq->writeable, &jq->lock);//atomically unlocks the mutex and waits for the condition variable to be signaled. When it is signaled, it re-acquires the mutex before returning.

  jq->buffer[jq->wp] = item;
  printf("%04x %2d -> [%d]\n",
         (unsigned int)((uintptr_t)pthread_self() & 0xffff), item, jq->wp);
  jq->wp = (jq->wp + 1) % jq->capacity;
  jq->size++;
  pthread_cond_signal(&jq->readable);//signal to a waiting consumer that there is now an item in the buffer
  pthread_mutex_unlock(&jq->lock);
}

job JQ_get(job_queue *jq) {
  pthread_mutex_lock(&jq->lock);
  while (jq->size == 0)
    pthread_cond_wait(&jq->readable, &jq->lock);//atomically unlocks the mutex and waits for the condition variable to be signaled. When it is signaled, it re-acquires the mutex before returning.
  job item = jq->buffer[jq->rp];
  printf("           [%d] -> %2d %04x\n", jq->rp, item,
         (unsigned int)((uintptr_t)pthread_self() & 0xffff));
  jq->rp = (jq->rp + 1) % jq->capacity;
  jq->size--;
  pthread_cond_signal(&jq->writeable);//signal to a waiting producer that there is now space in the buffer
  pthread_mutex_unlock(&jq->lock);
  return item;
}

void *producer(void *arg) {
  job_queue *jq = (job_queue *)arg;
  int i = 0;
  while (1)
    JQ_add(jq, i++ % 100);
}

void *consumer(void *arg) {
  job_queue *jq = (job_queue *)arg;
  while (1)
    JQ_get(jq);
}

int main() {
  printf("Starting basic test\n");
  job_queue *jq = JQ_init(8);
  int i;
  for (i = 0; i < 5; i++)
    JQ_add(jq, i);
  for (i = 0; i < 5; i++)
    JQ_get(jq);
  for (i = 0; i < 5; i++)
    JQ_add(jq, i);
  for (i = 0; i < 5; i++)
    JQ_get(jq);
  JQ_free(jq);
  printf("Starting concurrent test\n");
  // start n producers, m consumers in threads
  // producer just write incrementing integers to jq indefinitely
  // consumers just read/print them
  int n = 2;
  int m = 3;
  pthread_t prod[n], cons[m];
  jq = JQ_init(4);
  for (i = 0; i < n; i++)
    pthread_create(&prod[i], NULL, producer, jq);
  for (i = 0; i < m; i++)
    pthread_create(&cons[i], NULL, consumer, jq);
  for (i = 0; i < n; i++)
    pthread_join(prod[i], NULL);
  for (i = 0; i < m; i++)
    pthread_join(cons[i], NULL);
  JQ_free(jq);
  printf("OK\n");
}
