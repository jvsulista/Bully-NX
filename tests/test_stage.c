#include "bully_stage.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static void w16(unsigned char *p,uint16_t n) {p[0]=n;p[1]=n>>8;}
static void w32(unsigned char *p,uint32_t n) {for(int i=0;i<4;i++)p[i]=n>>(8*i);}
int main(void) {
  unsigned char e[128]={0}; size_t span; unsigned loads;
  memcpy(e,"\177ELF\001\001\001",7); w16(e+16,3);w16(e+18,40);
  w32(e+28,52);w16(e+40,52);w16(e+42,32);w16(e+44,1);
  w32(e+52,1);w32(e+56,100);w32(e+60,0);w32(e+68,4);w32(e+72,8);
  e[100]=1;e[101]=2;e[102]=3;e[103]=4;
  assert(bully_stage_verify(e,sizeof e,&span,&loads)==0 && span==8 && loads==1);
  w32(e+68,9);assert(bully_stage_verify(e,sizeof e,&span,&loads)!=0);
  w32(e+68,4);w32(e+56,127);assert(bully_stage_verify(e,sizeof e,&span,&loads)!=0);
  w32(e+56,100);w32(e+72,0xffffffffu);assert(bully_stage_verify(e,sizeof e,&span,&loads)!=0);
  assert(bully_stage_verify(e,51,&span,&loads)!=0);
  puts("PT_LOAD staging tests passed");
  return 0;
}
