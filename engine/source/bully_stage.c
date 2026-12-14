/* Non-executing ELF PT_LOAD staging probe. Deliberately independent of
 * code-memory syscalls and of the guest's constructors. */
#include "bully_stage.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define CAP (64u*1024u*1024u)
static uint16_t u16(const unsigned char *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1]<<8);
}
static uint32_t u32(const unsigned char *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
typedef struct {uint32_t off,va,fs,ms;} Segment;
int bully_stage_verify(const unsigned char *elf,size_t len,size_t *span,unsigned *loads) {
  if(!span || !loads) return -1;
  *span=0; *loads=0;
  if(!elf || len<52 || memcmp(elf,"\177ELF\001\001\001",7) ||
     u16(elf+16)!=3 || u16(elf+18)!=40 || u16(elf+40)!=52) return -1;
  uint32_t ph=u32(elf+28);
  unsigned stride=u16(elf+42), count=u16(elf+44);
  if(stride!=32 || !count || count>16 || (uint64_t)ph+32u*count>len) return -1;
  Segment seg[8];
  unsigned ns=0; size_t max=0;
  for(unsigned i=0;i<count;i++) {
    const unsigned char *p=elf+ph+32u*i;
    if(u32(p)!=1) continue;
    Segment s={u32(p+4),u32(p+8),u32(p+16),u32(p+20)};
    uint32_t align=u32(p+28);
    if(ns>=8 || s.fs>s.ms || (uint64_t)s.off+s.fs>len ||
       (uint64_t)s.va+s.ms>CAP ||
       (align>1 && ((align & (align-1)) || ((s.va-s.off)&(align-1))))) return -1;
    for(unsigned j=0;j<ns;j++)
      if(s.ms && seg[j].ms && s.va<(uint64_t)seg[j].va+seg[j].ms &&
         seg[j].va<(uint64_t)s.va+s.ms) return -1;
    seg[ns++]=s;
    if((size_t)s.va+s.ms>max) max=(size_t)s.va+s.ms;
  }
  if(!ns || !max) return -1;
  unsigned char *mem=calloc(1,max);
  if(!mem) return -2;
  for(unsigned i=0;i<ns;i++) memcpy(mem+seg[i].va,elf+seg[i].off,seg[i].fs);
  int rc=0;
  for(unsigned i=0;i<ns;i++) {
    Segment s=seg[i];
    if(memcmp(mem+s.va,elf+s.off,s.fs)) rc=-3;
    for(size_t j=s.fs;j<s.ms;j++) if(mem[s.va+j]) {rc=-3;break;}
  }
  free(mem);
  *span=max; *loads=ns;
  return rc;
}
