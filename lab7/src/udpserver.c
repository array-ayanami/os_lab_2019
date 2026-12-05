#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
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

  int sockfd, n;
  char *mesg = malloc((size_t)size_value);
  char ipadr[16];
  struct sockaddr_in servaddr;
  struct sockaddr_in cliaddr;
  if (mesg == NULL) {
    perror("malloc");
    return 1;
  }

  if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
    perror("socket problem");
    free(mesg);
    return 1;
  }

  memset(&servaddr, 0, sizeof(servaddr));
  servaddr.sin_family = AF_INET;
  servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
  servaddr.sin_port = htons((uint16_t)port_value);

  if (bind(sockfd, (struct sockaddr *)&servaddr, sizeof(servaddr)) < 0) {
    perror("bind problem");
    close(sockfd);
    free(mesg);
    return 1;
  }
  printf("SERVER starts...\n");

  while (1) {
    socklen_t len = sizeof(cliaddr);

    if ((n = recvfrom(sockfd, mesg, (size_t)size_value, 0,
                      (struct sockaddr *)&cliaddr, &len)) < 0) {
      perror("recvfrom");
      close(sockfd);
      free(mesg);
      return 1;
    }
    mesg[n < (ssize_t)size_value ? n : (ssize_t)size_value - 1] = '\0';

    printf("REQUEST %s      FROM %s : %d\n", mesg,
           inet_ntop(AF_INET, (void *)&cliaddr.sin_addr.s_addr, ipadr, 16),
           ntohs(cliaddr.sin_port));

    if (sendto(sockfd, mesg, n, 0, (struct sockaddr *)&cliaddr, len) < 0) {
      perror("sendto");
      close(sockfd);
      free(mesg);
      return 1;
    }
  }
}
