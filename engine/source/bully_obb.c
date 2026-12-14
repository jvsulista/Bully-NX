/* Streaming OBB integrity check; no write, extraction or skipped CRC. */
#include "bully_obb.h"
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <sys/stat.h>
#ifdef __SWITCH__
#include <miniz/miniz.h>
typedef mz_ulong BullyCrc;
static BullyCrc update_crc(BullyCrc crc,const unsigned char *buf,size_t n){return mz_crc32(crc,buf,n);}
#else
#include <zlib.h>
typedef uLong BullyCrc;
static BullyCrc update_crc(BullyCrc crc,const unsigned char *buf,size_t n){return crc32(crc,buf,(uInt)n);}
#endif
int bully_obb_verify_progress(const char *path,uint64_t size,uint32_t expected,BullyObbProgress progress,void *ctx,BullyObbResult *result){
 BullyObbResult r={0};int rc=0;FILE *f=NULL;unsigned char *buf=NULL;
 if(progress)progress(0,size,ctx);
 struct stat st;
 if(stat(path,&st)){r.system_error=errno;rc=-1;goto done;}
 if(!S_ISREG(st.st_mode)||st.st_size<0||(uint64_t)st.st_size!=size){rc=-6;goto done;}
 f=fopen(path,"rb");if(!f){r.system_error=errno;rc=-1;goto done;}
 const size_t cap=1024u*1024u;
 buf=malloc(cap);if(!buf){rc=-2;goto done;}
 BullyCrc crc=0;
 uint64_t last=0;
 size_t n;
 while((n=fread(buf,1,cap,f))!=0){
  if(n>size-r.bytes){rc=-3;break;}
  r.bytes+=n;crc=update_crc(crc,buf,n);r.crc=(uint32_t)crc;
  if(progress&&(r.bytes-last>=4u*1024u*1024u||r.bytes==size)){
   progress(r.bytes,size,ctx);last=r.bytes;
  }
 }
 if(ferror(f)){r.system_error=errno;rc=-4;}
 if(!rc&&(r.bytes!=size||r.crc!=expected))rc=-5;
 done:
 free(buf);if(f&&fclose(f)&&!rc){r.system_error=errno;rc=-4;}
 if(result)*result=r;
 return rc;
}
int bully_obb_verify_file(const char *path,uint64_t size,uint32_t crc){
 return bully_obb_verify_progress(path,size,crc,NULL,NULL,NULL);
}
