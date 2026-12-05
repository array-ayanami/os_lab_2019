#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "common.h"

struct FactorialArgs {
  uint64_t begin;
  uint64_t end;
  uint64_t mod;
  uint64_t result;
};

static void *ThreadFactorial(void *arg) {
  struct FactorialArgs *args = arg;
  uint64_t result = 1 % args->mod;

  for (uint64_t i = args->begin;; i++) {
    result = MultModulo(result, i, args->mod);
    if (i == args->end)
      break;
  }

  args->result = result;
  return NULL;
}

static int Factorial(const uint64_t request[3], size_t thread_count,
                     uint64_t *result) {
  uint64_t begin = request[0];
  uint64_t end = request[1];
  uint64_t mod = request[2];
  if (begin == 0 || begin > end || mod == 0) {
    fprintf(stderr, "Invalid factorial request\n");
    return 0;
  }

  uint64_t range_size = end - begin + 1;
  uint64_t active_threads = thread_count;
  if (range_size < active_threads)
    active_threads = range_size;

  if (active_threads > SIZE_MAX / sizeof(pthread_t) ||
      active_threads > SIZE_MAX / sizeof(struct FactorialArgs)) {
    fprintf(stderr, "Factorial range requires too many threads\n");
    return 0;
  }

  pthread_t *threads = malloc((size_t)active_threads * sizeof(*threads));
  struct FactorialArgs *args =
      malloc((size_t)active_threads * sizeof(*args));
  if (threads == NULL || args == NULL) {
    fprintf(stderr, "Cannot allocate memory for factorial threads\n");
    free(threads);
    free(args);
    return 0;
  }

  uint64_t base_chunk = range_size / active_threads;
  uint64_t remainder = range_size % active_threads;
  uint64_t current = begin;
  size_t created = 0;
  int thread_error = 0;

  for (uint64_t i = 0; i < active_threads; i++) {
    uint64_t chunk_size = base_chunk + (i < remainder ? 1 : 0);
    args[i].begin = current;
    args[i].end = current + chunk_size - 1;
    args[i].mod = mod;

    thread_error =
        pthread_create(&threads[i], NULL, ThreadFactorial, &args[i]);
    if (thread_error != 0)
      break;
    created++;
    if (i + 1 < active_threads)
      current = args[i].end + 1;
  }

  if (thread_error != 0) {
    fprintf(stderr, "pthread_create failed: %s\n", strerror(thread_error));
    for (size_t i = 0; i < created; i++)
      pthread_join(threads[i], NULL);
    free(threads);
    free(args);
    return 0;
  }

  int success = 1;
  for (size_t i = 0; i < created; i++) {
    int err = pthread_join(threads[i], NULL);
    if (err != 0) {
      fprintf(stderr, "pthread_join failed: %s\n", strerror(err));
      success = 0;
    }
  }

  uint64_t total = 1 % mod;
  for (size_t i = 0; i < (size_t)active_threads; i++)
    total = MultModulo(total, args[i].result, mod);

  free(threads);
  free(args);
  if (!success)
    return 0;

  *result = total;
  return 1;
}

static void HandleClient(int client_fd, size_t thread_count) {
  for (;;) {
    uint64_t request[3];
    int received = ReceiveAll(client_fd, request, sizeof(request));
    if (received == 0)
      return;
    if (received < 0) {
      fprintf(stderr, "Client request read failed: %s\n", strerror(errno));
      return;
    }

    fprintf(stdout, "Receive: %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
            request[0], request[1], request[2]);

    uint64_t result = 0;
    if (!Factorial(request, thread_count, &result))
      return;

    fprintf(stdout, "Total: %" PRIu64 "\n", result);
    if (SendAll(client_fd, &result, sizeof(result)) != 0) {
      fprintf(stderr, "Client response send failed: %s\n", strerror(errno));
      return;
    }
  }
}

static void PrintUsage(const char *program) {
  fprintf(stderr, "Usage: %s --port <1-65535> --tnum <positive number>\n",
          program);
}

int main(int argc, char **argv) {
  uint64_t port_value = 0;
  uint64_t thread_value = 0;
  bool have_port = false;
  bool have_threads = false;

  static const struct option options[] = {
      {"port", required_argument, NULL, 'p'},
      {"tnum", required_argument, NULL, 't'},
      {NULL, 0, NULL, 0},
  };

  int option;
  while ((option = getopt_long(argc, argv, "", options, NULL)) != -1) {
    switch (option) {
    case 'p':
      if (have_port || !ParseUint64(optarg, &port_value) || port_value == 0 ||
          port_value > UINT16_MAX) {
        fprintf(stderr, "--port must be a value from 1 to 65535\n");
        return 1;
      }
      have_port = true;
      break;
    case 't':
      if (have_threads || !ParseUint64(optarg, &thread_value) ||
          thread_value == 0 || thread_value > SIZE_MAX ||
          thread_value > SIZE_MAX / sizeof(pthread_t) ||
          thread_value > SIZE_MAX / sizeof(struct FactorialArgs)) {
        fprintf(stderr, "--tnum must be a positive supported integer\n");
        return 1;
      }
      have_threads = true;
      break;
    default:
      PrintUsage(argv[0]);
      return 1;
    }
  }

  if (optind != argc || !have_port || !have_threads) {
    PrintUsage(argv[0]);
    return 1;
  }

  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
    perror("socket");
    return 1;
  }

  int opt_val = 1;
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt_val,
                 sizeof(opt_val)) < 0) {
    perror("setsockopt");
    close(server_fd);
    return 1;
  }

  struct sockaddr_in server = {0};
  server.sin_family = AF_INET;
  server.sin_port = htons((uint16_t)port_value);
  server.sin_addr.s_addr = htonl(INADDR_ANY);

  if (bind(server_fd, (struct sockaddr *)&server, sizeof(server)) < 0) {
    perror("bind");
    close(server_fd);
    return 1;
  }

  if (listen(server_fd, 128) < 0) {
    perror("listen");
    close(server_fd);
    return 1;
  }

  printf("Server listening at %" PRIu64 "\n", port_value);
  fflush(stdout);

  for (;;) {
    struct sockaddr_in client;
    socklen_t client_len = sizeof(client);
    int client_fd = accept(server_fd, (struct sockaddr *)&client, &client_len);
    if (client_fd < 0) {
      if (errno == EINTR)
        continue;
      perror("accept");
      continue;
    }

    HandleClient(client_fd, (size_t)thread_value);
    close(client_fd);
  }
}
