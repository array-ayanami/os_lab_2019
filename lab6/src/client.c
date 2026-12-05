#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <netdb.h>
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

struct Server {
  char *host;
  uint16_t port;
};

struct ServerTask {
  const struct Server *server;
  uint64_t begin;
  uint64_t end;
  uint64_t mod;
  uint64_t result;
  char error[256];
};

static char *Trim(char *text) {
  while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n')
    text++;

  size_t len = strlen(text);
  while (len > 0 &&
         (text[len - 1] == ' ' || text[len - 1] == '\t' ||
          text[len - 1] == '\r' || text[len - 1] == '\n')) {
    text[--len] = '\0';
  }

  return text;
}

static void FreeServers(struct Server *servers, size_t count) {
  for (size_t i = 0; i < count; i++)
    free(servers[i].host);
  free(servers);
}

static int LoadServers(const char *path, struct Server **servers_out,
                       size_t *count_out) {
  FILE *file = fopen(path, "r");
  if (file == NULL) {
    fprintf(stderr, "Cannot open servers file '%s': %s\n", path,
            strerror(errno));
    return 0;
  }

  struct Server *servers = NULL;
  size_t count = 0;
  size_t capacity = 0;
  char *line = NULL;
  size_t line_capacity = 0;
  size_t line_number = 0;
  int success = 1;

  while (getline(&line, &line_capacity, file) != -1) {
    line_number++;
    char *comment = strchr(line, '#');
    if (comment != NULL)
      *comment = '\0';

    char *entry = Trim(line);
    if (*entry == '\0')
      continue;

    char *separator = strchr(entry, ':');
    if (separator == NULL || strchr(separator + 1, ':') != NULL) {
      fprintf(stderr,
              "%s:%zu: expected server address in host:port format\n", path,
              line_number);
      success = 0;
      break;
    }

    *separator = '\0';
    char *host = Trim(entry);
    char *port_text = Trim(separator + 1);
    uint64_t port = 0;
    if (*host == '\0' || !ParseUint64(port_text, &port) || port == 0 ||
        port > UINT16_MAX) {
      fprintf(stderr, "%s:%zu: invalid server address or port\n", path,
              line_number);
      success = 0;
      break;
    }

    if (count == capacity) {
      size_t new_capacity = capacity == 0 ? 4 : capacity * 2;
      if (new_capacity < capacity ||
          new_capacity > SIZE_MAX / sizeof(*servers)) {
        fprintf(stderr, "Too many servers in '%s'\n", path);
        success = 0;
        break;
      }
      struct Server *new_servers =
          realloc(servers, new_capacity * sizeof(*servers));
      if (new_servers == NULL) {
        fprintf(stderr, "Cannot allocate memory for server list\n");
        success = 0;
        break;
      }
      servers = new_servers;
      capacity = new_capacity;
    }

    servers[count].host = strdup(host);
    if (servers[count].host == NULL) {
      fprintf(stderr, "Cannot allocate memory for server address\n");
      success = 0;
      break;
    }
    servers[count].port = (uint16_t)port;
    count++;
  }

  if (ferror(file)) {
    fprintf(stderr, "Error reading servers file '%s'\n", path);
    success = 0;
  }
  free(line);
  fclose(file);

  if (success && count == 0) {
    fprintf(stderr, "Servers file '%s' contains no servers\n", path);
    success = 0;
  }
  if (!success) {
    FreeServers(servers, count);
    return 0;
  }

  *servers_out = servers;
  *count_out = count;
  return 1;
}

static void SetTaskError(struct ServerTask *task, const char *message) {
  snprintf(task->error, sizeof(task->error), "%s", message);
}

static void *RunServerTask(void *arg) {
  struct ServerTask *task = arg;
  char port[6];
  snprintf(port, sizeof(port), "%u", (unsigned int)task->server->port);

  struct addrinfo hints = {0};
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;

  struct addrinfo *addresses = NULL;
  int gai_error =
      getaddrinfo(task->server->host, port, &hints, &addresses);
  if (gai_error != 0) {
    snprintf(task->error, sizeof(task->error), "getaddrinfo: %s",
             gai_strerror(gai_error));
    return NULL;
  }

  int socket_fd = -1;
  int last_error = 0;
  for (struct addrinfo *address = addresses; address != NULL;
       address = address->ai_next) {
    socket_fd = socket(address->ai_family, address->ai_socktype,
                       address->ai_protocol);
    if (socket_fd < 0) {
      last_error = errno;
      continue;
    }
    if (connect(socket_fd, address->ai_addr, address->ai_addrlen) == 0)
      break;

    last_error = errno;
    close(socket_fd);
    socket_fd = -1;
  }
  freeaddrinfo(addresses);

  if (socket_fd < 0) {
    if (last_error == 0)
      last_error = EHOSTUNREACH;
    snprintf(task->error, sizeof(task->error), "connection failed: %s",
             strerror(last_error));
    return NULL;
  }

  uint64_t request[3] = {task->begin, task->end, task->mod};
  if (SendAll(socket_fd, request, sizeof(request)) != 0) {
    snprintf(task->error, sizeof(task->error), "send failed: %s",
             strerror(errno));
    close(socket_fd);
    return NULL;
  }
  int receive_result =
      ReceiveAll(socket_fd, &task->result, sizeof(task->result));
  if (receive_result != 1) {
    if (receive_result == 0)
      SetTaskError(task, "server closed the connection without a response");
    else
      snprintf(task->error, sizeof(task->error), "receive failed: %s",
               strerror(errno));
    close(socket_fd);
    return NULL;
  }

  close(socket_fd);
  return NULL;
}

static void PrintUsage(const char *program) {
  fprintf(stderr,
          "Usage: %s --k <number> --mod <positive number> --servers <file>\n",
          program);
}

int main(int argc, char **argv) {
  uint64_t k = 0;
  uint64_t mod = 0;
  const char *servers_path = NULL;
  bool have_k = false;
  bool have_mod = false;
  bool have_servers = false;

  static const struct option options[] = {
      {"k", required_argument, NULL, 'k'},
      {"mod", required_argument, NULL, 'm'},
      {"servers", required_argument, NULL, 's'},
      {NULL, 0, NULL, 0},
  };

  int option;
  while ((option = getopt_long(argc, argv, "", options, NULL)) != -1) {
    bool *seen = NULL;
    switch (option) {
    case 'k':
      seen = &have_k;
      if (*seen || !ParseUint64(optarg, &k)) {
        fprintf(stderr, "Invalid or duplicate --k value\n");
        return 1;
      }
      break;
    case 'm':
      seen = &have_mod;
      if (*seen || !ParseUint64(optarg, &mod) || mod == 0) {
        fprintf(stderr, "--mod must be a positive uint64 value\n");
        return 1;
      }
      break;
    case 's':
      if (have_servers) {
        fprintf(stderr, "Duplicate --servers argument\n");
        return 1;
      }
      servers_path = optarg;
      have_servers = true;
      break;
    default:
      PrintUsage(argv[0]);
      return 1;
    }
    if (seen != NULL)
      *seen = true;
  }

  if (optind != argc || !have_k || !have_mod || !have_servers) {
    PrintUsage(argv[0]);
    return 1;
  }

  if (k == 0) {
    printf("answer: %" PRIu64 "\n", 1 % mod);
    return 0;
  }

  struct Server *servers = NULL;
  size_t server_count = 0;
  if (!LoadServers(servers_path, &servers, &server_count))
    return 1;

  size_t active_servers = server_count;
  if (k < (uint64_t)active_servers)
    active_servers = (size_t)k;

  if (active_servers > SIZE_MAX / sizeof(pthread_t) ||
      active_servers > SIZE_MAX / sizeof(struct ServerTask)) {
    fprintf(stderr, "Too many active servers\n");
    FreeServers(servers, server_count);
    return 1;
  }

  pthread_t *threads = malloc(active_servers * sizeof(*threads));
  struct ServerTask *tasks = calloc(active_servers, sizeof(*tasks));
  if (threads == NULL || tasks == NULL) {
    fprintf(stderr, "Cannot allocate memory for server tasks\n");
    free(threads);
    free(tasks);
    FreeServers(servers, server_count);
    return 1;
  }

  uint64_t base_chunk = k / (uint64_t)active_servers;
  uint64_t remainder = k % (uint64_t)active_servers;
  uint64_t current = 1;
  size_t created = 0;
  int thread_error = 0;

  for (size_t i = 0; i < active_servers; i++) {
    uint64_t chunk_size = base_chunk + (i < remainder ? 1 : 0);
    tasks[i].server = &servers[i];
    tasks[i].begin = current;
    tasks[i].end = current + chunk_size - 1;
    tasks[i].mod = mod;

    thread_error = pthread_create(&threads[i], NULL, RunServerTask, &tasks[i]);
    if (thread_error != 0)
      break;
    created++;
    if (i + 1 < active_servers)
      current = tasks[i].end + 1;
  }

  if (thread_error != 0) {
    fprintf(stderr, "pthread_create failed: %s\n", strerror(thread_error));
    for (size_t i = 0; i < created; i++)
      pthread_join(threads[i], NULL);
    free(threads);
    free(tasks);
    FreeServers(servers, server_count);
    return 1;
  }

  int success = 1;
  for (size_t i = 0; i < created; i++) {
    int err = pthread_join(threads[i], NULL);
    if (err != 0) {
      fprintf(stderr, "pthread_join failed: %s\n", strerror(err));
      success = 0;
    }
  }

  uint64_t answer = 1 % mod;
  for (size_t i = 0; i < active_servers; i++) {
    if (tasks[i].error[0] != '\0') {
      fprintf(stderr, "Server %s:%u: %s\n", tasks[i].server->host,
              (unsigned int)tasks[i].server->port, tasks[i].error);
      success = 0;
    } else {
      answer = MultModulo(answer, tasks[i].result, mod);
    }
  }

  free(threads);
  free(tasks);
  FreeServers(servers, server_count);

  if (!success)
    return 1;
  printf("answer: %" PRIu64 "\n", answer);
  return 0;
}
