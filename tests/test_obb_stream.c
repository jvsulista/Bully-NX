#include "bully_obb.h"
#include <assert.h>
#include <stdio.h>
typedef struct{uint64_t last;unsigned calls;} Progress;
static void on_progress(uint64_t done,uint64_t total,void *ctx){
 Progress *p=ctx;assert(done>=p->last&&done<=total);p->last=done;p->calls++;
}
int main(int argc,char **argv){
 assert(argc==2);
 FILE *f=fopen(argv[1],"wb");assert(f);
 assert(fwrite("123456789",1,9,f)==9);assert(fclose(f)==0);
 Progress p={0};BullyObbResult r={0};
 assert(!bully_obb_verify_progress(argv[1],9,0xcbf43926u,on_progress,&p,&r));
 assert(p.calls==2&&p.last==9&&r.bytes==9&&r.crc==0xcbf43926u);
 assert(bully_obb_verify_file(argv[1],8,0xcbf43926u)==-6);
 assert(bully_obb_verify_file(argv[1],9,0xcbf43927u)==-5);
 assert(remove(argv[1])==0);
 assert(bully_obb_verify_progress(argv[1],9,0xcbf43926u,NULL,NULL,&r)==-1&&r.system_error);
 puts("OBB streaming CRC and progress tests passed");return 0;
}
