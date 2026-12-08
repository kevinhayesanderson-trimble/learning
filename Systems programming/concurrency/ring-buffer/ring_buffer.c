#include <pthread.h>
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
  pthread_cond_t not_full;
  pthread_cond_t not_empty;
};

job_queue *JQ_init(int capacity) {
  job_queue *jq = malloc(sizeof(job_queue));
  jq->buffer = malloc(capacity * sizeof(job));
  jq->capacity = capacity;
  jq->size = 0;
  jq->wp = 0;
  jq->rp = 0;
  pthread_mutex_init(&jq->lock, NULL);
  pthread_cond_init(&jq->not_full, NULL);
  pthread_cond_init(&jq->not_empty, NULL);
  return jq;
}

void JQ_free(job_queue *jq) {
  pthread_cond_destroy(&jq->not_full);
  pthread_cond_destroy(&jq->not_empty);
  pthread_mutex_destroy(&jq->lock);
  free(jq->buffer);
  free(jq);
}

void JQ_add(job_queue *jq, job item) {
  pthread_mutex_lock(&jq->lock);
  while (jq->size == jq->capacity)
    pthread_cond_wait(&jq->not_full, &jq->lock);
  jq->buffer[jq->wp] = item;
  printf("%d -> [%d]\n", item, jq->wp);
  jq->wp = (jq->wp + 1) % jq->capacity;
  jq->size++;
  pthread_cond_signal(&jq->not_empty);
  pthread_mutex_unlock(&jq->lock);
}

job JQ_get(job_queue *jq) {
  pthread_mutex_lock(&jq->lock);
  while (jq->size == 0)
    pthread_cond_wait(&jq->not_empty, &jq->lock);
  job item = jq->buffer[jq->rp];
  printf("     [%d] -> %d\n", jq->rp, item);
  jq->rp = (jq->rp + 1) % jq->capacity;
  jq->size--;
  pthread_cond_signal(&jq->not_full);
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
  int n = 1;
  int m = 1;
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
