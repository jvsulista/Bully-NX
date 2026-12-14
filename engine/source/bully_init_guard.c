/* ELF32 ARM dynamic initialization audit. android32's section-based
 * constructor execution must not run if PT_DYNAMIC disagrees. */
#include "bully_init_guard.h"
#include <string.h>
#include <stdint.h>
static uint16_t rd16(const unsigned char *p){return (uint16_t)p[0]|((uint16_t)p[1]<<8);}
static uint32_t rd32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int span(size_t n,uint32_t o,uint32_t sz){return (uint64_t)o+sz<=n;}
static int file_mapped(const unsigned char *e,uint32_t ph,unsigned count,uint32_t va,uint32_t off,uint32_t len){
  for(unsigned i=0;i<count;i++){
    const unsigned char *p=e+ph+32u*i;
    uint32_t start=rd32(p+8),size=rd32(p+16);
    if(rd32(p)==1&&va>=start&&(uint64_t)va+len<=(uint64_t)start+size&&
       (uint64_t)off==(uint64_t)rd32(p+4)+va-start)return 1;
  }
  return 0;
}
int bully_init_guard(const unsigned char *e,size_t n,BullyInitInfo *info){
  if(!info)return -1;
  memset(info,0,sizeof *info);
  if(!e||n<52||memcmp(e,"\177ELF\001\001\001",7)||rd16(e+16)!=3||rd16(e+18)!=40)return -1;
  uint32_t ph=rd32(e+28),sh=rd32(e+32);
  unsigned pc=rd16(e+44),sc=rd16(e+48),si=rd16(e+50);
  if(rd16(e+42)!=32||rd16(e+46)!=40||!pc||pc>16||!sc||si>=sc||!span(n,ph,32u*pc)||!span(n,sh,40u*sc))return -2;
  const unsigned char *dyn=NULL,*arr=NULL;
  for(unsigned i=0;i<pc;i++){
    const unsigned char *p=e+ph+i*32u;
    if(rd32(p)==2){
      if(dyn)return -3;
      dyn=p;
    }
  }
  if(!dyn)return -3;
  uint32_t off=rd32(dyn+4),size=rd32(dyn+16);
  if(!size||size%8||!span(n,off,size)||!file_mapped(e,ph,pc,rd32(dyn+8),off,size))return -3;
  int ended=0,got_addr=0,got_size=0;
  uint32_t bytes=0;
  for(uint32_t o=0;o<size;o+=8){
    uint32_t tag=rd32(e+off+o),value=rd32(e+off+o+4);
    if(!tag){ended=1;break;}
    if(tag==25){if(got_addr++)return -4;info->dynamic_address=value;}
    if(tag==27){if(got_size++)return -4;bytes=value;}
    /* DT_INIT or preinit are not served by the section-only constructor code. */
    if((tag==12||tag==32||tag==33)&&value)return -4;
  }
  if(!ended||got_addr!=got_size||bytes%4)return -4;
  info->dynamic_count=bytes/4;
  const unsigned char *ss=e+sh+si*40u;
  uint32_t so=rd32(ss+16),sz=rd32(ss+20);
  if(!span(n,so,sz))return -5;
  for(unsigned i=0;i<sc;i++){
    const unsigned char *s=e+sh+i*40u;
    uint32_t x=rd32(s);
    if(x>=sz||!memchr(e+so+x,0,sz-x))return -5;
    if(!strcmp((const char*)e+so+x,".init_array")){
      if(arr)return -5;
      arr=s;
    }
  }
  if(arr){
    uint32_t ao=rd32(arr+16),as=rd32(arr+20),va=rd32(arr+12);
    if(rd32(arr+4)!=14||as%4||!span(n,ao,as)||
       (as&&!file_mapped(e,ph,pc,va,ao,as)))return -6;
    info->section_address=va;info->section_count=as/4;
  }
  if(info->dynamic_count!=info->section_count||
    (info->dynamic_count&&info->dynamic_address!=info->section_address))return 1;
  return 0;
}
