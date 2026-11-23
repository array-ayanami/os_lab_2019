#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

struct FactorialArgs {
  uint64_t begin;
  uint64_t end;
  uint64_t mod;
  uint64_t *total;
  pthread_mutex_t *mutex;
};

static int ParseUint64(const char *text, uint64_t *value) {
  char *end = NULL;
  errno = 0;
  unsigned long long parsed = strtoull(text, &end, 10);
  if (errno != 0 || text[0] == '\0' || *end != '\0' || parsed > UINT64_MAX) {
    return 0;
  }
  *value = (uint64_t)parsed;
  return 1;
}

static void *WorkerFactorial(void *arg) {
  struct FactorialArgs *args = arg;
  uint64_t local_prod = 1 % args->mod;

  for (uint64_t i = args->begin; i <= args->end; i++) {
    local_prod = (local_prod * (i % args->mod)) % args->mod;
  }

  pthread_mutex_lock(args->mutex);
  *args->total = ((*args->total) * local_prod) % args->mod;
  pthread_mutex_unlock(args->mutex);

  return NULL;
}

static void PrintUsage(const char *prog_name) {
  fprintf(stderr, "Usage: %s -k num --pnum=num --mod=num\n", prog_name);
}

int main(int argc, char **argv) {
  uint64_t k = 0;
  uint64_t pnum = 0;
  uint64_t mod = 0;
  int have_k = 0;
  int have_pnum = 0;
  int have_mod = 0;

  static const struct option long_options[] = {
      {"k", required_argument, NULL, 'k'},
      {"pnum", required_argument, NULL, 'p'},
      {"mod", required_argument, NULL, 'm'},
      {NULL, 0, NULL, 0},
  };

  int opt;
  while ((opt = getopt_long(argc, argv, "k:p:m:", long_options, NULL)) != -1) {
    uint64_t *dst = NULL;
    int *flag = NULL;
    switch (opt) {
      case 'k':
        dst = &k;
        flag = &have_k;
        break;
      case 'p':
        dst = &pnum;
        flag = &have_pnum;
        break;
      case 'm':
        dst = &mod;
        flag = &have_mod;
        break;
      default:
        PrintUsage(argv[0]);
        return 1;
    }

    if (*flag || !ParseUint64(optarg, dst)) {
      fprintf(stderr, "Error: invalid or duplicate argument\n");
      return 1;
    }
    *flag = 1;
  }

  if (optind != argc || !have_k || !have_pnum || !have_mod || pnum == 0 ||
      mod == 0) {
    PrintUsage(argv[0]);
    return 1;
  }

  uint64_t total = 1 % mod;
  if (k <= 1) {
    printf("%" PRIu64 "\n", total);
    return 0;
  }

  uint64_t range_len = k;
  uint64_t active_threads = pnum < range_len ? pnum : range_len;

  pthread_t *threads = malloc(sizeof(*threads) * (size_t)active_threads);
  struct FactorialArgs *args = malloc(sizeof(*args) * (size_t)active_threads);
  if (threads == NULL || args == NULL) {
    fprintf(stderr, "Error: memory allocation failed\n");
    free(threads);
    free(args);
    return 1;
  }

  pthread_mutex_t mutex;
  if (pthread_mutex_init(&mutex, NULL) != 0) {
    fprintf(stderr, "Error: pthread_mutex_init failed\n");
    free(threads);
    free(args);
    return 1;
  }

  uint64_t base_chunk = range_len / active_threads;
  uint64_t remainder = range_len % active_threads;
  uint64_t current = 1;
  uint64_t created = 0;

  for (uint64_t i = 0; i < active_threads; i++) {
    uint64_t len = base_chunk + (i < remainder ? 1 : 0);
    args[i].begin = current;
    args[i].end = current + len - 1;
    args[i].mod = mod;
    args[i].total = &total;
    args[i].mutex = &mutex;
    current += len;

    int err = pthread_create(&threads[i], NULL, WorkerFactorial, &args[i]);
    if (err != 0) {
      fprintf(stderr, "Error: pthread_create failed: %d\n", err);
      for (uint64_t j = 0; j < created; j++) {
        pthread_join(threads[j], NULL);
      }
      pthread_mutex_destroy(&mutex);
      free(threads);
      free(args);
      return 1;
    }
    created++;
  }

  for (uint64_t i = 0; i < created; i++) {
    int err = pthread_join(threads[i], NULL);
    if (err != 0) {
      fprintf(stderr, "Error: pthread_join failed: %d\n", err);
      pthread_mutex_destroy(&mutex);
      free(threads);
      free(args);
      return 1;
    }
  }

  pthread_mutex_destroy(&mutex);
  free(threads);
  free(args);

  printf("%" PRIu64 "\n", total);
  return 0;
}