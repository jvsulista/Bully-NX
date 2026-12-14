#include "bully_mode.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
  assert(bully_creation_mode(0666)==0644);
  assert(bully_creation_mode(0777)==0755);
  assert(bully_exchange_umask(0)==0022);
  assert(bully_creation_mode(0666)==0666);
  assert(bully_exchange_umask(077)==0);
  assert(bully_creation_mode(0777)==0700);
  assert(bully_exchange_umask(017777)==077);
  assert(bully_creation_mode(0666)==0);
  assert(bully_exchange_umask(022)==0777);
  puts("Guest umask tests passed");
  return 0;
}
