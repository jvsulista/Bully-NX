/* Guest process creation-mask state. The SD filesystem does not enforce
 * POSIX user/group permission bits; this is not a security boundary. */
#include "bully_mode.h"
static uint32_t guest_mask=0022u;
uint32_t bully_exchange_umask(uint32_t mode) {
  return __atomic_exchange_n(&guest_mask,mode&0777u,__ATOMIC_SEQ_CST);
}
uint32_t bully_creation_mode(uint32_t requested) {
  return requested&~__atomic_load_n(&guest_mask,__ATOMIC_SEQ_CST);
}
