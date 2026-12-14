/* Deadline bookkeeping, independent of Horizon services. */
#include "bully_alarm.h"
#include <limits.h>
unsigned bully_alarm_exchange(uint64_t *deadline,uint64_t now,unsigned seconds){
  uint64_t left=*deadline>now?*deadline-now:0;
  uint64_t prior=left/1000000000ull+(left%1000000000ull!=0);
  uint64_t delta=(uint64_t)seconds*1000000000ull;
  *deadline=seconds?(UINT64_MAX-now<delta?UINT64_MAX:now+delta):0;
  return prior>UINT_MAX?UINT_MAX:(unsigned)prior;
}
uint32_t bully_alarm_dns_budget(uint64_t deadline,uint64_t now,uint32_t fallback){
  if(!deadline)return fallback;
  if(deadline<=now)return 0;
  uint64_t left=deadline-now;
  uint64_t ms=left/1000000ull+(left%1000000ull!=0);
  return ms>UINT32_MAX?UINT32_MAX:(uint32_t)ms;
}
