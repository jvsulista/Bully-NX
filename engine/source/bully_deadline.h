#ifndef BULLY_DEADLINE_H
#define BULLY_DEADLINE_H
#include <stdint.h>
/* monotonic nanoseconds; a positive timeout is mandatory */
uint64_t bully_deadline_after(uint64_t now,uint32_t milliseconds);
uint64_t bully_deadline_remaining(uint64_t now,uint64_t deadline);
#endif
