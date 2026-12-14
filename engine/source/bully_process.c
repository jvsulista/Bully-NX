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

#include "bully_mode.h"
/* The single-process guest has no Linux parent in its virtual PID namespace.
 * vfork fails, so it cannot enter the child-only path expecting a parent. */
b_pid_t b_getppid(void) {
  return 0;
}
/* Preserve POSIX exchange/restore semantics for guest creation mode bits.
 * FAT/exFAT cannot enforce POSIX permissions. */
b_mode_t b_umask(b_mode_t mode) {
  return bully_exchange_umask(mode);
}
