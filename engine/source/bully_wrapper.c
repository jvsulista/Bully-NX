#include "bully_wrapper.h"
#include <string.h>
static uint16_t h(const unsigned char *p){return p[0]|(uint16_t)p[1]<<8;}
static uint32_t w(const unsigned char *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static const unsigned char *map(const unsigned char *e,size_t n,uint32_t ph,unsigned pc,uint32_t va,uint32_t len,int exec){
 for(unsigned i=0;i<pc;i++){const unsigned char *p=e+ph+32*i;uint32_t v=w(p+8),o=w(p+4),s=w(p+16);if(w(p)==1&&(!exec||(w(p+24)&1))&&va>=v&&(uint64_t)va+len<=(uint64_t)v+s&&(uint64_t)o+s<=n)return e+o+(va-v);}return NULL;
}
int bully_wrapper_verify(const unsigned char *e,size_t n,uint32_t dyn_address,uint32_t dyn_count,uint32_t sec_address,uint32_t sec_count){
 if(!e||n<52||memcmp(e,"\177ELF\001\001\001",7)||h(e+18)!=40||h(e+42)!=32||dyn_address!=0xb203ccu||dyn_count!=0||sec_address!=dyn_address||sec_count!=558)return -1;
 uint32_t ph=w(e+28);unsigned pc=h(e+44);if(!pc||pc>16||(uint64_t)ph+32u*pc>n)return -1;
 const unsigned char *code=map(e,n,ph,pc,0xe58000u,104,1),*array=map(e,n,ph,pc,sec_address,sec_count*4,0);
 if(!code||!array||crc(code,104)!=0xe6829934u||w(code+0x5c)!=sec_count||(uint32_t)(0xe5801cu+w(code+0x58))!=sec_address)return -2;
 uint32_t original=0xe58044u+w(code+0x60);if(!map(e,n,ph,pc,original&~1u,2,1))return -2;
 for(unsigned i=0;i<sec_count;i++){uint32_t target=w(array+4*i);if(target&&target!=0xffffffffu&&!map(e,n,ph,pc,target&~1u,2,1))return -3;}
 return 0;
}
