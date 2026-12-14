#include "bully_manifest.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void w16(unsigned char *p,unsigned v){p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);}
static void w32(unsigned char *p,uint32_t v){w16(p,v);w16(p+2,v>>16);}
static size_t build(unsigned char *b,int utf8,size_t *attr){
 const char *ss[]={"manifest","package","com.example.game","versionName","2.3.4","versionCode","http://schemas.android.com/apk/res/android"};
 memset(b,0,2048);
 unsigned char *s=b+8;w16(s,1);w16(s+2,28);w32(s+8,7);w32(s+16,utf8?256:0);w32(s+20,56);
 size_t off=56;
 for(unsigned i=0;i<7;i++){
  w32(s+28+4*i,(uint32_t)(off-56));
  size_t n=strlen(ss[i]);
  if(utf8){s[off++]=(unsigned char)n;s[off++]=(unsigned char)n;memcpy(s+off,ss[i],n);off+=n+1;}
  else{w16(s+off,(unsigned)n);off+=2;for(size_t j=0;j<n;j++){w16(s+off,(unsigned char)ss[i][j]);off+=2;}off+=2;}
 }
 off=(off+3)&~(size_t)3;w32(s+4,(uint32_t)off);
 unsigned char *e=s+off;w16(e,0x102);w16(e+2,16);w32(e+4,96);
 w32(e+16,UINT32_MAX);w32(e+20,0);w16(e+24,20);w16(e+26,20);w16(e+28,3);
 unsigned char *a=e+36;*attr=(size_t)(a-b);
 for(unsigned i=0;i<3;i++){w32(a, i?6:UINT32_MAX);w32(a+4,1+2*i);w32(a+8,UINT32_MAX);w16(a+12,8);a[15]=i==2?0x10:3;w32(a+16,i==2?23:2+2*i);a+=20;}
 size_t n=(size_t)(e-b)+96;w16(b,3);w16(b+2,8);w32(b+4,(uint32_t)n);return n;
}
int main(void){
 unsigned char b[2048];BullyManifest m;
 for(int utf8=0;utf8<=1;utf8++){
  size_t attr,n=build(b,utf8,&attr);
  assert(!bully_manifest_parse(b,n,&m));
  assert(!strcmp(m.package,"com.example.game")&&!strcmp(m.version,"2.3.4")&&m.code==23);
  for(size_t i=0;i<n;i++)assert(bully_manifest_parse(b,i,&m));
  w32(b+attr+20+16,UINT32_MAX);assert(bully_manifest_parse(b,n,&m));
  n=build(b,utf8,&attr);w32(b+attr+40+4,3);assert(bully_manifest_parse(b,n,&m));
  n=build(b,utf8,&attr);w32(b+attr+40+16,0);assert(bully_manifest_parse(b,n,&m));
 }
 puts("Binary Android manifest tests passed");return 0;
}
