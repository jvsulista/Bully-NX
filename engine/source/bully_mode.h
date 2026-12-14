#ifndef BULLY_MODE_H
#define BULLY_MODE_H
#include <stdint.h>
uint32_t bully_exchange_umask(uint32_t mode);
uint32_t bully_creation_mode(uint32_t requested);
#endif
