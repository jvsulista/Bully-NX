#include "bully_alarm.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
int main(void){
  uint64_t d=0;
  assert(bully_alarm_exchange(&d,100,2)==0);
  assert(d==2000000100ull);
  assert(bully_alarm_dns_budget(d,100,15000)==2000);
  assert(bully_alarm_exchange(&d,1000000200ull,3)==1);
  assert(bully_alarm_dns_budget(d,d,15000)==0);
  assert(bully_alarm_exchange(&d,d,0)==0&&d==0);
  assert(bully_alarm_dns_budget(0,100,15000)==15000);
  assert(bully_alarm_exchange(&d,UINT64_MAX-5,1)==0&&d==UINT64_MAX);
  puts("Scoped DNS alarm tests passed");return 0;
}
