#include "bully_mem_range.h"
int bully_range_contains(uintptr_t base,size_t size,uintptr_t p,size_t n){
 return size<=UINTPTR_MAX-base&&p>=base&&p-base<=size&&n<=size-(p-base);
}
int bully_page_span(uintptr_t addr,size_t len,uintptr_t *start,size_t *size){
 if(!start||!size||!len||len>UINTPTR_MAX-addr||addr+len>UINTPTR_MAX-4095u)return -1;
 uintptr_t lo=addr&~(uintptr_t)4095u,hi=(addr+len+4095u)&~(uintptr_t)4095u;
 *start=lo;*size=hi-lo;return 0;
}
