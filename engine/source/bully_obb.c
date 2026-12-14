/* Streaming OBB integrity check, bounded memory, no write or extraction. */
#include "bully_obb.h"
#include <stdio.h>
#include <stdlib.h>
#include <zlib.h>
int bully_obb_verify_file(const char *path,uint64_t expected_size,uint32_t expected_crc) {
  FILE *f=fopen(path,"rb");
  if(!f)return -1;
  const size_t cap=256u*1024u;
  unsigned char *buf=malloc(cap);
  if(!buf){fclose(f);return -2;}
  uint64_t total=0;
  uLong crc=crc32(0L,Z_NULL,0);
  int rc=0;
  size_t n;
  while((n=fread(buf,1,cap,f))!=0){
    total+=n;
    if(total>expected_size){rc=-3;break;}
    crc=crc32(crc,buf,(uInt)n);
  }
  if(ferror(f))rc=-4;
  if(!rc&&(total!=expected_size||(uint32_t)crc!=expected_crc))rc=-5;
  free(buf);
  fclose(f);
  return rc;
}
