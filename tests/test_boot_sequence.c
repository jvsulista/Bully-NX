#include "bully_boot_sequence.h"
#include <assert.h>
#include <stdio.h>
typedef struct {int fail_at,n;int event[10];} T;
static int emit(void *p,int value){T *t=p;t->event[t->n++]=value;return t->n==t->fail_at?-1:0;}
static int vm(void *p){return emit(p,10);}
static int map(void *p,unsigned i,int defer){assert(defer==(i==BULLY_LIMIT||i==BULLY_CLEO));return emit(p,20+(int)i);}
static int ctor(void *p,unsigned i){assert(i==BULLY_IMM||i==BULLY_FASTMAN);return emit(p,30+(int)i);}
static int load(void *p,unsigned i){assert(i==BULLY_IMM||i==BULLY_GAME);return emit(p,40+(int)i);}
int main(void){
 const BullyBootOps ops={vm,map,ctor,load};const int expected[]={10,20,21,22,23,24,31,41,30,42};
 T t={0};assert(!bully_boot_sequence(&ops,&t));assert(t.n==10);
 for(int i=0;i<t.n;i++)assert(t.event[i]==expected[i]);
 for(int i=1;i<=10;i++){T f={.fail_at=i};assert(bully_boot_sequence(&ops,&f)<0);assert(f.n==i);}
 assert(bully_jni_version_supported(0x10004));assert(bully_jni_version_supported(0x10006));
 assert(!bully_jni_version_supported(-1));assert(!bully_jni_version_supported(0));
 puts("Native startup sequence and failure propagation tests passed");return 0;
}
