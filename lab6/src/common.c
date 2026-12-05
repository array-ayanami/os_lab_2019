#include "common.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <sys/socket.h>

static uint64_t AddModulo(uint64_t a, uint64_t b, uint64_t mod) {
  return a >= mod - b ? a - (mod - b) : a + b;
}

uint64_t MultModulo(uint64_t a, uint64_t b, uint64_t mod) {
  uint64_t result = 0;
  a %= mod;

  while (b > 0) {
    if (b % 2 == 1)
      result = AddModulo(result, a, mod);
    a = AddModulo(a, a, mod);
    b /= 2;
  }

  return result;
}

int ParseUint64(const char *text, uint64_t *value) {
  if (text == NULL || value == NULL || text[0] < '0' || text[0] > '9')
    return 0;

  errno = 0;
  char *end = NULL;
  unsigned long long parsed = strtoull(text, &end, 10);
  if (errno != 0 || end == text || *end != '\0')
    return 0;
#if ULLONG_MAX > UINT64_MAX
  if (parsed > UINT64_MAX)
    return 0;
#endif

  *value = (uint64_t)parsed;
  return 1;
}

int SendAll(int socket_fd, const void *buffer, size_t size) {
  const unsigned char *data = buffer;
  size_t sent = 0;

  while (sent < size) {
    ssize_t result = send(socket_fd, data + sent, size - sent, MSG_NOSIGNAL);
    if (result < 0) {
      if (errno == EINTR)
        continue;
      return -1;
    }
    if (result == 0) {
      errno = EPIPE;
      return -1;
    }
    sent += (size_t)result;
  }

  return 0;
}

int ReceiveAll(int socket_fd, void *buffer, size_t size) {
  unsigned char *data = buffer;
  size_t received = 0;

  while (received < size) {
    ssize_t result = recv(socket_fd, data + received, size - received, 0);
    if (result < 0) {
      if (errno == EINTR)
        continue;
      return -1;
    }
    if (result == 0) {
      if (received == 0)
        return 0;
      errno = ECONNRESET;
      return -1;
    }
    received += (size_t)result;
  }

  return 1;
}
