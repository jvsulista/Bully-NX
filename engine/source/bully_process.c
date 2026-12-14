/* Explicit failure for unsupported POSIX operations. Horizon cannot fork
 * a Linux guest process or deliver Linux signals on an alternate stack.
 * These imports are ABI-bound, NOT functionally implemented. */
#include "bionic.h"
#include "util.h"
b_pid_t b_vfork(void) {
  debugPrintf("[bully] vfork unavailable on Horizon\n");
  b_set_errno(L_ENOSYS);
  return -1;
}
int b_sigaltstack(const void *ss,void *old_ss) {
  (void)ss;(void)old_ss;
  debugPrintf("[bully] sigaltstack unavailable on Horizon\n");
  b_set_errno(L_ENOSYS);
  return -1;
}
