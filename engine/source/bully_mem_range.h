#ifndef BULLY_MEM_RANGE_H
#define BULLY_MEM_RANGE_H
#include <stddef.h>
#include <stdint.h>
int bully_range_contains(uintptr_t base,size_t size,uintptr_t p,size_t n);
int bully_page_span(uintptr_t addr,size_t len,uintptr_t *start,size_t *size);
#endif
