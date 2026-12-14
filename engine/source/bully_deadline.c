#include "bully_deadline.h"
#include <stdint.h>
uint64_t bully_deadline_after(uint64_t now,uint32_t milliseconds) {
  uint64_t delta=(uint64_t)milliseconds*1000000ull;
  return UINT64_MAX-now<delta?UINT64_MAX:now+delta;
}
uint64_t bully_deadline_remaining(uint64_t now,uint64_t deadline) {
  return deadline>now?deadline-now:0;
}
