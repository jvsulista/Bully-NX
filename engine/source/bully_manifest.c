#include "bully_manifest.h"
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
typedef struct {const unsigned char *p;size_t n,head,start;uint32_t count,flags;} Pool;
static int len8(const unsigned char *p,size_t n,size_t *i,size_t *v){
 if(*i>=n)return -1;
 unsigned a=p[(*i)++];if(a&128){if(*i>=n)return -1;a=((a&127)<<8)|p[(*i)++];}
 *v=a;return 0;
}
static int str_at(const Pool *s,uint32_t index,char *out,size_t cap){
 if(!s->p||index>=s->count||!cap)return -1;
 size_t off=u32(s->p+s->head+4u*index);
 if(off>=s->n-s->start)return -1;
 size_t i=s->start+off,n=0;
 if(s->flags&256){
  size_t chars;if(len8(s->p,s->n,&i,&chars)||len8(s->p,s->n,&i,&n))return -1;
  if(n>=cap||n>=s->n-i||s->p[i+n]||chars!=n)return -1;
  for(size_t j=0;j<n;j++)if(s->p[i+j]<32||s->p[i+j]>=127)return -1;
  memcpy(out,s->p+i,n);
 }else{
  if(s->n-i<2)return -1;
  n=u16(s->p+i);i+=2;
  if(n&32768){if(s->n-i<2)return -1;n=((n&32767)<<16)|u16(s->p+i);i+=2;}
  if(n>=cap||s->n-i<2||n>(s->n-i-2)/2||u16(s->p+i+2*n))return -1;
  for(size_t j=0;j<n;j++){unsigned c=u16(s->p+i+2*j);if(c<32||c>=127)return -1;out[j]=(char)c;}
 }
 out[n]=0;return 0;
}
int bully_manifest_parse(const void *data,size_t len,BullyManifest *out){
 const unsigned char *p=data;
 if(!p||!out||len<8||len>1024u*1024u||u16(p)!=3||u16(p+2)!=8||u32(p+4)!=len)return -1;
 Pool s={0};BullyManifest m={0};unsigned got=0;
 for(size_t off=8;off<len;){
  if(len-off<8)return -1;
  const unsigned char *c=p+off;
  unsigned type=u16(c),head=u16(c+2);size_t n=u32(c+4);
  if(head<8||n<head||n>len-off)return -1;
  if(type==1){
   if(s.p||head<28)return -1;
   s=(Pool){c,n,head,u32(c+20),u32(c+8),u32(c+16)};
   if(s.start<head||s.start>=n||s.count>(s.start-head)/4)return -1;
  }else if(type==0x102){
   if(head<16||n-head<20||!s.p)return -1;
   const unsigned char *e=c+head;char tag[32];
   if(str_at(&s,u32(e+4),tag,sizeof tag)||strcmp(tag,"manifest"))return -1;
   size_t a=u16(e+8),stride=u16(e+10),count=u16(e+12);
   if(a<20||a>n-head||stride<20||count>(n-head-a)/stride)return -1;
   for(size_t i=0;i<count;i++){
    const unsigned char *v=e+a+i*stride;char name[64],ns[96];
    if(str_at(&s,u32(v+4),name,sizeof name))return -1;
    unsigned bit=!strcmp(name,"package")?1:!strcmp(name,"versionName")?2:!strcmp(name,"versionCode")?4:0;
    if(!bit)continue;
    uint32_t namespace_id=u32(v);
    if(bit==1){if(namespace_id!=UINT32_MAX)continue;}
    else if(str_at(&s,namespace_id,ns,sizeof ns)||strcmp(ns,"http://schemas.android.com/apk/res/android"))continue;
    if((got&bit)||u16(v+12)!=8||v[14])return -1;
    if(bit==4){if(v[15]!=0x10&&v[15]!=0x11)return -1;m.code=u32(v+16);}
    else{
     if(v[15]!=3)return -1;
     char *dest=bit==1?m.package:m.version;size_t cap=bit==1?sizeof m.package:sizeof m.version;
     if(str_at(&s,u32(v+16),dest,cap)||!*dest)return -1;
    }
    got|=bit;
   }
   if(got!=7||!m.code)return -1;
   *out=m;return 0;
  }
  off+=n;
 }
 return -1;
}
