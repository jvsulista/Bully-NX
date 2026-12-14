#include "bully_mem_range.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 uintptr_t p;size_t n;
 assert(bully_page_span(0x1234,0x1000,&p,&n)==0&&p==0x1000&&n==0x2000);
 assert(bully_page_span(0x1000,0x1000,&p,&n)==0&&p==0x1000&&n==0x1000);
 assert(bully_page_span(UINTPTR_MAX-1,8,&p,&n)<0);
 assert(bully_page_span(1,0,&p,&n)<0);
 assert(bully_range_contains(0x1000,4096,0x1ffc,4));
 assert(!bully_range_contains(0x1000,4096,0x1ffc,5));
 assert(!bully_range_contains(UINTPTR_MAX-1,4,UINTPTR_MAX-1,1));
 assert(!bully_range_contains(0x1000,4096,0xfff,1));
 puts("Guest memory range tests passed");return 0;
}
