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
  fprintf(stderr, "Usage: %s <port> <buffer-size>\n", program);
}

int main(int argc, char **argv) {
  if (argc != 3) {
    PrintUsage(argv[0]);
    return 1;
  }

  char *port_end = NULL;
  errno = 0;
  unsigned long port_value = strtoul(argv[1], &port_end, 10);
  if (errno != 0 || *argv[1] == '\0' || *port_end != '\0' ||
      port_value == 0 || port_value > UINT16_MAX) {
    fprintf(stderr, "Invalid port: %s\n", argv[1]);
    return 1;
  }

  char *size_end = NULL;
  errno = 0;
  unsigned long size_value = strtoul(argv[2], &size_end, 10);
  if (errno != 0 || *argv[2] == '\0' || *size_end != '\0' ||
      size_value == 0 || size_value > SIZE_MAX) {
    fprintf(stderr, "Invalid buffer size: %s\n", argv[2]);
    return 1;
  }

  const size_t kSize = sizeof(struct sockaddr_in);
  char *buf = malloc((size_t)size_value);
  if (buf == NULL) {
    perror("malloc");
    return 1;
  }

  int lfd, cfd;
  int nread;
  struct sockaddr_in servaddr;
  struct sockaddr_in cliaddr;

  if ((lfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
    perror("socket");
    free(buf);
    return 1;
  }

  memset(&servaddr, 0, kSize);
  servaddr.sin_family = AF_INET;
  servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
  servaddr.sin_port = htons((uint16_t)port_value);

  if (bind(lfd, (struct sockaddr *)&servaddr, kSize) < 0) {
    perror("bind");
    free(buf);
    close(lfd);
    return 1;
  }

  if (listen(lfd, 5) < 0) {
    perror("listen");
    free(buf);
    close(lfd);
    return 1;
  }

  while (1) {
    socklen_t clilen = kSize;

    if ((cfd = accept(lfd, (struct sockaddr *)&cliaddr, &clilen)) < 0) {
      perror("accept");
      free(buf);
      close(lfd);
      return 1;
    }
    printf("connection established\n");

    while ((nread = read(cfd, buf, (size_t)size_value)) > 0) {
      (void)write(1, buf, nread);
    }

    if (nread == -1) {
      perror("read");
      close(cfd);
      free(buf);
      close(lfd);
      return 1;
    }
    close(cfd);
  }
}
