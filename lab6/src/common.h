#ifndef LAB6_COMMON_H
#define LAB6_COMMON_H

#include <stddef.h>
#include <stdint.h>

uint64_t MultModulo(uint64_t a, uint64_t b, uint64_t mod);
int ParseUint64(const char *text, uint64_t *value);
int SendAll(int socket_fd, const void *buffer, size_t size);
int ReceiveAll(int socket_fd, void *buffer, size_t size);

#endif
