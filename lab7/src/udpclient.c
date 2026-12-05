#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>

#include <arpa/inet.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>

static void PrintUsage(const char *program) {
  fprintf(stderr, "Usage: %s <server-ip> <port> <buffer-size>\n", program);
}

int main(int argc, char **argv) {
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

  int sockfd, n;
  char *sendline = malloc((size_t)size_value);
  char *recvline = malloc((size_t)size_value + 1);
  struct sockaddr_in servaddr;
  if (sendline == NULL || recvline == NULL) {
    perror("malloc");
    free(sendline);
    free(recvline);
    return 1;
  }

  memset(&servaddr, 0, sizeof(servaddr));
  servaddr.sin_family = AF_INET;
  servaddr.sin_port = htons((uint16_t)port_value);

  if (inet_pton(AF_INET, argv[1], &servaddr.sin_addr) < 0) {
    perror("inet_pton problem");
    free(sendline);
    free(recvline);
    return 1;
  }
  if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
    perror("socket problem");
    free(sendline);
    free(recvline);
    return 1;
  }

  (void)write(1, "Enter string\n", 13);

  while ((n = read(0, sendline, (size_t)size_value)) > 0) {
    if (sendto(sockfd, sendline, n, 0, (struct sockaddr *)&servaddr,
               sizeof(servaddr)) == -1) {
      perror("sendto problem");
      close(sockfd);
      free(sendline);
      free(recvline);
      return 1;
    }

    n = recvfrom(sockfd, recvline, (size_t)size_value, 0, NULL, NULL);
    if (n == -1) {
      perror("recvfrom problem");
      close(sockfd);
      free(sendline);
      free(recvline);
      return 1;
    }

    recvline[n < (ssize_t)size_value ? n : (ssize_t)size_value] = '\0';
    printf("REPLY FROM SERVER= %s\n", recvline);
  }
  close(sockfd);
  free(sendline);
  free(recvline);
  return 0;
}
