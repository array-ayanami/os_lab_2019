#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
  int value;
  pthread_mutex_t mutex;
} CounterMonitor;

void monitor_init(CounterMonitor *m, int initial_value) {
  m->value = initial_value;
  if (pthread_mutex_init(&m->mutex, NULL) != 0) {
    perror("pthread_mutex_init");
    exit(1);
  }
}

void monitor_destroy(CounterMonitor *m) {
  pthread_mutex_destroy(&m->mutex);
}

/* Операция монитора: потокобезопасно инкрементирует счётчик */
int monitor_increment(CounterMonitor *m, const char *action_name) {
  unsigned long k;
  int work;

  pthread_mutex_lock(&m->mutex);

  printf("%s\n", action_name);
  work = m->value;
  printf("counter = %d\n", work);
  work++;
  for (k = 0; k < 500000; k++)
    ; /* long cycle */
  m->value = work;
  work = m->value;

  pthread_mutex_unlock(&m->mutex);
  return work;
}

/* Операция монитора: потокобезопасно читает текущее значение */
int monitor_get(CounterMonitor *m) {
  int val;
  pthread_mutex_lock(&m->mutex);
  val = m->value;
  pthread_mutex_unlock(&m->mutex);
  return val;
}

void *do_one_thing(void *arg) {
  CounterMonitor *m = (CounterMonitor *)arg;
  for (int i = 0; i < 50; i++) {
    monitor_increment(m, "doing one thing");
  }
  return NULL;
}

void *do_another_thing(void *arg) {
  CounterMonitor *m = (CounterMonitor *)arg;
  for (int i = 0; i < 50; i++) {
    monitor_increment(m, "doing another thing");
  }
  return NULL;
}

void do_wrap_up(int counter) {
  printf("All done, counter = %d\n", counter);
}

int main(void) {
  pthread_t thread1, thread2;
  CounterMonitor monitor;

  monitor_init(&monitor, 0);

  if (pthread_create(&thread1, NULL, do_one_thing, &monitor) != 0) {
    perror("pthread_create");
    exit(1);
  }

  if (pthread_create(&thread2, NULL, do_another_thing, &monitor) != 0) {
    perror("pthread_create");
    exit(1);
  }

  if (pthread_join(thread1, NULL) != 0) {
    perror("pthread_join");
    exit(1);
  }

  if (pthread_join(thread2, NULL) != 0) {
    perror("pthread_join");
    exit(1);
  }

  do_wrap_up(monitor_get(&monitor));
  monitor_destroy(&monitor);

  return 0;
}