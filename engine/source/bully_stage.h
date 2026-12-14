#ifndef BULLY_STAGE_H
#define BULLY_STAGE_H
#include <stddef.h>
/* Validate and copy PT_LOAD segments to non-executable RW memory. No relocations. */
int bully_stage_verify(const unsigned char *elf,size_t len,size_t *span,unsigned *loads);
#endif
