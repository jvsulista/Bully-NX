#ifndef BULLY_ALARM_H
#define BULLY_ALARM_H
#include <stdint.h>
unsigned bully_alarm_exchange(uint64_t *deadline,uint64_t now,unsigned seconds);
uint32_t bully_alarm_dns_budget(uint64_t deadline,uint64_t now,uint32_t fallback);
#endif
