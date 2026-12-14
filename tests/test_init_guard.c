#include "bully_init_guard.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static void p16(unsigned char *p,uint16_t v){p[0]=v;p[1]=v>>8;}
static void p32(unsigned char *p,uint32_t v){for(int i=0;i<4;i++)p[i]=v>>(8*i);}
int main(void){
  unsigned char e[512]={0};BullyInitInfo info;
  memcpy(e,"\177ELF\001\001\001",7);p16(e+16,3);p16(e+18,40);
  p32(e+28,52);p32(e+32,256);p16(e+42,32);p16(e+44,2);p16(e+46,40);p16(e+48,3);p16(e+50,1);
  p32(e+52,1);p32(e+52+16,512);p32(e+52+20,512);
  p32(e+84,2);p32(e+88,128);p32(e+92,128);p32(e+100,24);p32(e+104,24);
  p32(e+128,25);p32(e+132,160);p32(e+136,27);p32(e+140,8);
  memcpy(e+400,"\0.shstrtab\0.init_array\0",23);
  p32(e+296,1);p32(e+300,3);p32(e+312,400);p32(e+316,23);
  p32(e+336,11);p32(e+340,14);p32(e+348,160);p32(e+352,160);p32(e+356,8);
  assert(bully_init_guard(e,sizeof e,&info)==0&&info.dynamic_count==2&&info.section_count==2);
  p32(e+140,0);assert(bully_init_guard(e,sizeof e,&info)==1&&info.dynamic_count==0&&info.section_count==2);
  p32(e+140,8);p32(e+132,164);assert(bully_init_guard(e,sizeof e,&info)==1);
  p32(e+132,160);p32(e+140,7);assert(bully_init_guard(e,sizeof e,&info)<0);
  p32(e+140,8);p32(e+352,510);assert(bully_init_guard(e,sizeof e,&info)<0);
  assert(bully_init_guard(e,100,&info)<0);
  puts("Dynamic constructor guard tests passed");return 0;
}
