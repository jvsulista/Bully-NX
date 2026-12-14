#include "bully_stream_range.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
int main(void){
 assert(bully_stream_range(10,0,10));
 assert(bully_stream_range(10,10,0));
 assert(bully_stream_range(0,0,0));
 assert(!bully_stream_range(10,10,1));
 assert(!bully_stream_range(10,-1,1));
 assert(!bully_stream_range(10,0,-1));
 assert(!bully_stream_range(10,1,INT32_MAX));
 assert(!bully_stream_range(INT32_MAX,INT32_MAX,1));
 assert(bully_stream_range(INT32_MAX,INT32_MAX-1,1));
 puts("Java asset byte-array range tests passed");
 return 0;
}
