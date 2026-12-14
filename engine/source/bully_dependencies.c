#include "bully_dependencies.h"
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)p[0]|((uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int valid(size_t len,uint32_t off,uint32_t size){return (uint64_t)off+size<=len;}
static const unsigned char *backed(const unsigned char *e,size_t len,uint32_t ph,unsigned n,uint32_t va,uint32_t size){
 for(unsigned i=0;i<n;i++){
  const unsigned char *p=e+ph+32u*i;
  uint32_t v=u32(p+8),o=u32(p+4),s=u32(p+16);
  if(u32(p)==1&&va>=v&&(uint64_t)va+size<=(uint64_t)v+s&&valid(len,o,s))
   return e+o+(va-v);
 }
 return NULL;
}
int bully_read_dependencies(const unsigned char *e,size_t len,const char *const *names,unsigned n,uint32_t *mask){
 static const char *const platform[]={"libandroid.so","liblog.so","libEGL.so","libGLESv2.so","libstdc++.so","libm.so","libc.so","libdl.so"};
 if(!mask||!names||!n||n>BULLY_MAX_MODULES)return -1;
 *mask=0;
 if(!e||len<52||memcmp(e,"\177ELF\001\001\001",7)||u16(e+16)!=3||u16(e+18)!=40||u16(e+42)!=32)return -1;
 unsigned pc=u16(e+44);uint32_t ph=u32(e+28);
 if(!pc||pc>16||!valid(len,ph,32u*pc))return -1;
 const unsigned char *dyn=NULL;uint32_t ds=0;
 for(unsigned i=0;i<pc;i++){
  const unsigned char *p=e+ph+32u*i;
  if(u32(p)!=2)continue;
  if(dyn)return -1;
  ds=u32(p+16);
  if(!ds||ds%8||!valid(len,u32(p+4),ds))return -1;
  dyn=backed(e,len,ph,pc,u32(p+8),ds);
  if(dyn!=e+u32(p+4))return -1;
 }
 if(!dyn)return -1;
 uint32_t strva=0,strsz=0,needed[64];unsigned nn=0;int end=0,va_seen=0,sz_seen=0;
 for(uint32_t off=0;off<ds;off+=8){
  uint32_t tag=u32(dyn+off),value=u32(dyn+off+4);
  if(!tag){end=1;break;}
  if(tag==5){if(va_seen++)return -1;strva=value;}
  if(tag==10){if(sz_seen++)return -1;strsz=value;}
  if(tag==1){if(nn==64)return -1;needed[nn++]=value;}
 }
 if(!end||!va_seen||!sz_seen||!strsz)return -1;
 const unsigned char *str=backed(e,len,ph,pc,strva,strsz);
 if(!str)return -1;
 for(unsigned k=0;k<nn;k++){
  uint32_t off=needed[k];int known=0;
  if(off>=strsz||!memchr(str+off,0,strsz-off))return -1;
  const char *name=(const char*)str+off;
  for(unsigned i=0;i<n;i++)if(names[i]&&!strcmp(names[i],name)){*mask|=1u<<i;known=1;break;}
  if(!known)for(unsigned i=0;i<sizeof platform/sizeof platform[0];i++)if(!strcmp(platform[i],name)){known=1;break;}
  if(!known)return -2;
 }
 return 0;
}
static int visit(const uint32_t *deps,unsigned n,unsigned i,uint32_t *active,uint32_t *done,unsigned *order,unsigned *pos){
 uint32_t bit=1u<<i;
 if(*done&bit)return 0;
 if(*active&bit)return -1;
 *active|=bit;
 for(unsigned j=0;j<n;j++)if((deps[i]&(1u<<j))&&visit(deps,n,j,active,done,order,pos))return -1;
 *active&=~bit;*done|=bit;order[(*pos)++]=i;
 return 0;
}
int bully_dependency_order(const uint32_t *deps,unsigned n,unsigned root,unsigned *order,uint32_t *startup_mask){
 if(!deps||!order||!startup_mask||!n||n>BULLY_MAX_MODULES||root>=n)return -1;
 uint32_t validmask=(1u<<n)-1,active=0,done=0;unsigned pos=0;
 for(unsigned i=0;i<n;i++)if(deps[i]&~validmask)return -1;
 if(visit(deps,n,root,&active,&done,order,&pos))return -1;
 *startup_mask=done;
 for(unsigned i=0;i<n;i++)if(visit(deps,n,i,&active,&done,order,&pos))return -1;
 return 0;
}
