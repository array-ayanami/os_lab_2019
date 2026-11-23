#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static pthread_mutex_t mutex_a = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_b = PTHREAD_MUTEX_INITIALIZER;

static void *ThreadOne(void *arg) {
  (void)arg;
  printf("[Поток 1] Захватываю mutex_a...\n");
  pthread_mutex_lock(&mutex_a);
  printf("[Поток 1] Захватил mutex_a.\n");

  sleep(1);

  printf("[Поток 1] Пытаюсь захватить mutex_b...\n");
  pthread_mutex_lock(&mutex_b);
  printf("[Поток 1] Захватил mutex_b.\n");

  pthread_mutex_unlock(&mutex_b);
  pthread_mutex_unlock(&mutex_a);
  return NULL;
}

static void *ThreadTwo(void *arg) {
  (void)arg;
  printf("[Поток 2] Захватываю mutex_b...\n");
  pthread_mutex_lock(&mutex_b);
  printf("[Поток 2] Захватил mutex_b.\n");

  sleep(1);

  printf("[Поток 2] Пытаюсь захватить mutex_a...\n");
  pthread_mutex_lock(&mutex_a);
  printf("[Поток 2] Захватил mutex_a.\n");

  pthread_mutex_unlock(&mutex_a);
  pthread_mutex_unlock(&mutex_b);
  return NULL;
}

int main(void) {
  pthread_t t1, t2;

  if (pthread_create(&t1, NULL, ThreadOne, NULL) != 0) {
    perror("pthread_create");
    return 1;
  }
  if (pthread_create(&t2, NULL, ThreadTwo, NULL) != 0) {
    perror("pthread_create");
    return 1;
  }

  pthread_join(t1, NULL);
  pthread_join(t2, NULL);

  printf("Программа успешно завершилась.\n");
  return 0;
}