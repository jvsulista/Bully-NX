#include "bully_dependencies.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static void p16(unsigned char *p,uint16_t v){p[0]=v;p[1]=v>>8;}
static void p32(unsigned char *p,uint32_t v){for(int i=0;i<4;i++)p[i]=v>>(8*i);}
int main(void){
 unsigned char e[256]={0};uint32_t mask;const char *const names[]={"libA.so","libB.so"};
 memcpy(e,"\177ELF\001\001\001",7);p16(e+16,3);p16(e+18,40);p32(e+28,52);p16(e+42,32);p16(e+44,2);
 p32(e+52,1);p32(e+68,256);p32(e+72,256);
 p32(e+84,2);p32(e+88,128);p32(e+92,128);p32(e+100,40);p32(e+104,40);
 p32(e+128,5);p32(e+132,180);p32(e+136,10);p32(e+140,32);
 p32(e+144,1);p32(e+148,1);p32(e+152,1);p32(e+156,9);
 memcpy(e+180,"\0libB.so\0libc.so\0",17);
 assert(bully_read_dependencies(e,sizeof e,names,2,&mask)==0&&mask==2);
 memcpy(e+189,"libX.so",7);assert(bully_read_dependencies(e,sizeof e,names,2,&mask)==-2);
 p32(e+156,100);assert(bully_read_dependencies(e,sizeof e,names,2,&mask)<0);
 uint32_t deps[]={0,0,3,1,0};unsigned order[5];
 assert(bully_dependency_order(deps,5,2,order,&mask)==0&&mask==7&&order[0]==0&&order[1]==1&&order[2]==2&&order[3]==3&&order[4]==4);
 deps[0]=4;assert(bully_dependency_order(deps,5,2,order,&mask)<0);
 deps[0]=32;assert(bully_dependency_order(deps,5,2,order,&mask)<0);
 puts("ELF dependency tests passed");return 0;
}
