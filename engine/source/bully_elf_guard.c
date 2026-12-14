/* Bounds-check the section-driven tables consumed by android32's loader.
 * No executable mappings or guest instructions. */
#include "bully_elf_guard.h"
#include <stdint.h>
#include <string.h>
static uint16_t h(const unsigned char *p){return (uint16_t)p[0]|((uint16_t)p[1]<<8);}
static uint32_t w(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int range(size_t n,uint32_t off,uint32_t size){return (uint64_t)off+size<=n;}
static int string_at(const unsigned char *s,uint32_t n,uint32_t off){return off<n&&memchr(s+off,0,n-off)!=NULL;}
static int mapped(const unsigned char *e,uint32_t ph,unsigned pc,uint32_t va,uint32_t sz,uint32_t off,int backed){
  for(unsigned i=0;i<pc;i++){
    const unsigned char *p=e+ph+32*i;
    if(w(p)!=1)continue;
    uint32_t v=w(p+8),extent=w(p+(backed?16:20));
    if(va>=v && (uint64_t)va+sz<=(uint64_t)v+extent &&
       (!backed || (uint64_t)off==(uint64_t)w(p+4)+va-v)) return 1;
  }
  return 0;
}
int bully_elf_guard(const unsigned char *e,size_t n,unsigned *relocs){
  if(!relocs)return -1;
  *relocs=0;
  if(!e||n<52||memcmp(e,"\177ELF\001\001\001",7)||h(e+16)!=3||h(e+18)!=40)return -1;
  uint32_t ph=w(e+28),sh=w(e+32);
  unsigned pc=h(e+44),sc=h(e+48),si=h(e+50);
  if(h(e+42)!=32||h(e+46)!=40||!pc||pc>16||!sc||si>=sc||!range(n,ph,pc*32u)||!range(n,sh,sc*40u))return -2;
  const unsigned char *namesec=e+sh+si*40u;
  uint32_t no=w(namesec+16),ns=w(namesec+20);
  if(!range(n,no,ns))return -2;
  const unsigned char *names=e+no,*sym=NULL,*str=NULL,*rel[2]={0};
  for(unsigned i=0;i<sc;i++){
    const unsigned char *s=e+sh+i*40u;
    uint32_t x=w(s);
    if(!string_at(names,ns,x))return -3;
    const char *name=(const char*)names+x;
    const unsigned char **dest=NULL;
    if(!strcmp(name,".dynsym"))dest=&sym;
    else if(!strcmp(name,".dynstr"))dest=&str;
    else if(!strcmp(name,".rel.dyn"))dest=&rel[0];
    else if(!strcmp(name,".rel.plt"))dest=&rel[1];
    if(!dest)continue;
    if(*dest||!range(n,w(s+16),w(s+20))||!mapped(e,ph,pc,w(s+12),w(s+20),w(s+16),1))return -4;
    *dest=s;
  }
  if(!sym||!str||w(sym+36)!=16||w(sym+20)%16||!w(sym+20)||w(sym+4)!=11||w(str+4)!=3)return -5;
  unsigned count=w(sym+20)/16;
  const unsigned char *syms=e+w(sym+16),*strings=e+w(str+16);
  uint32_t strsize=w(str+20);
  for(unsigned i=0;i<count;i++)if(!string_at(strings,strsize,w(syms+16*i)))return -5;
  for(unsigned k=0;k<2;k++){
    const unsigned char *s=rel[k];
    if(!s)continue;
    if(w(s+4)!=9||w(s+36)!=8||w(s+20)%8)return -6;
    const unsigned char *p=e+w(s+16);
    for(unsigned i=0;i<w(s+20)/8;i++,p+=8){
      uint32_t target=w(p),info=w(p+4),type=info&255u;
      if(info>>8>=count||(target&3u)||!mapped(e,ph,pc,target,4,0,0))return -7;
      if(type!=2&&type!=21&&type!=22&&type!=23)return -8;
      (*relocs)++;
    }
  }
  return 0;
}
