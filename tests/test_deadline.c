#include "bully_deadline.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
int main(void){
  assert(bully_deadline_after(5,10)==10000005ull);
  assert(bully_deadline_remaining(5,10000005ull)==10000000ull);
  assert(bully_deadline_remaining(10000005ull,10000005ull)==0);
  assert(bully_deadline_remaining(10000006ull,10000005ull)==0);
  assert(bully_deadline_after(UINT64_MAX-1,1)==UINT64_MAX);
  assert(bully_deadline_after(0,UINT32_MAX)==4294967295000000ull);
  puts("DNS deadline tests passed");
  return 0;
}
