#ifndef BULLY_ELF_GUARD_H
#define BULLY_ELF_GUARD_H
#include <stddef.h>
/* Called after bully_stage_verify, before handing exact verified bytes to so_load. */
int bully_elf_guard(const unsigned char *elf,size_t len,unsigned *relocs);
#endif
