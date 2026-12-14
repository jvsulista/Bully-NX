#include "bully_boot_sequence.h"
int bully_jni_version_supported(int v){
 return v==0x00010001||v==0x00010002||v==0x00010004||v==0x00010006;
}
int bully_boot_sequence(const BullyBootOps *o,void *ctx){
 if(!o||!o->init_vm||!o->map||!o->construct||!o->onload)return -1;
 if(o->init_vm(ctx))return -2;
 /* Map all already relocated modules so original dlopen can find them.
  * Only plugin constructors are deferred. No plugin JNI result is fabricated. */
 for(unsigned i=0;i<BULLY_MODULE_COUNT;i++)
  if(o->map(ctx,i,i==BULLY_LIMIT||i==BULLY_CLEO))return -3;
 if(o->construct(ctx,BULLY_IMM))return -4;
 if(o->onload(ctx,BULLY_IMM))return -5;
 if(o->construct(ctx,BULLY_FASTMAN))return -6;
 /* Never execute libBully's section-based array here: its verified original
  * JNI_OnLoad is responsible for that exact array. */
 if(o->onload(ctx,BULLY_GAME))return -7;
 return 0;
}
