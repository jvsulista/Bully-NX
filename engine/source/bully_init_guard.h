#ifndef BULLY_INIT_GUARD_H
#define BULLY_INIT_GUARD_H
#include <stddef.h>
#include <stdint.h>
typedef struct {
  uint32_t dynamic_address,dynamic_count,section_address,section_count;
} BullyInitInfo;
/* 0: consistent; 1: dynamic/section mismatch; negative: malformed/unsupported.
 * Never calls constructors and never rewrites the APK. */
int bully_init_guard(const unsigned char *elf,size_t len,BullyInitInfo *info);
#endif
