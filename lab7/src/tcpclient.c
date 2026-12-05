#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>

static void PrintUsage(const char *program) {
  fprintf(stderr, "Usage: %s <server-ip> <port> <buffer-size>\n", program);
}

int main(int argc, char *argv[]) {
  if (argc != 4) {
    PrintUsage(argv[0]);
    return 1;
  }

  char *port_end = NULL;
  errno = 0;
  unsigned long port_value = strtoul(argv[2], &port_end, 10);
  if (errno != 0 || *argv[2] == '\0' || *port_end != '\0' ||
      port_value == 0 || port_value > UINT16_MAX) {
    fprintf(stderr, "Invalid port: %s\n", argv[2]);
    return 1;
  }

  char *size_end = NULL;
  errno = 0;
  unsigned long size_value = strtoul(argv[3], &size_end, 10);
  if (errno != 0 || *argv[3] == '\0' || *size_end != '\0' ||
      size_value == 0 || size_value > SIZE_MAX) {
    fprintf(stderr, "Invalid buffer size: %s\n", argv[3]);
    return 1;
  }

  const size_t kSize = sizeof(struct sockaddr_in);
  int fd;
  int nread;
  char *buf = malloc((size_t)size_value);
  struct sockaddr_in servaddr;
  if (buf == NULL) {
    perror("malloc");
    return 1;
  }

  if ((fd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
    perror("socket creating");
    free(buf);
    return 1;
  }

  memset(&servaddr, 0, kSize);
  servaddr.sin_family = AF_INET;

  if (inet_pton(AF_INET, argv[1], &servaddr.sin_addr) <= 0) {
    perror("bad address");
    close(fd);
    free(buf);
    return 1;
  }

  servaddr.sin_port = htons((uint16_t)port_value);

  if (connect(fd, (struct sockaddr *)&servaddr, kSize) < 0) {
    perror("connect");
    close(fd);
    free(buf);
    return 1;
  }

  (void)write(1, "Input message to send\n", 22);
  while ((nread = read(0, buf, (size_t)size_value)) > 0) {
    if (write(fd, buf, nread) < 0) {
      perror("write");
      close(fd);
      free(buf);
      return 1;
    }
  }

  close(fd);
  free(buf);
  return 0;
}
