/* Bounded PNG reader for the actual RGBA8 non-interlaced APK atlases.
 * CRC, zlib length, scanline filters and dimensions are checked. */
#include "bully_png.h"
#include <stdlib.h>
#include <string.h>
#ifdef BULLY_PNG_HOST
#include <zlib.h>
#define PNG_CRC crc32
#define PNG_UNCOMPRESS uncompress
typedef uLongf PngLen;
#else
#include <miniz/miniz.h>
#define PNG_CRC mz_crc32
#define PNG_UNCOMPRESS mz_uncompress
typedef mz_ulong PngLen;
#endif
#define MAX_SIDE 4096u
#define MAX_BYTES (32u*1024u*1024u)
static uint32_t be(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static unsigned char paeth(int a,int b,int c){
 int p=a+b-c,x=abs(p-a),y=abs(p-b),z=abs(p-c);
 return (unsigned char)(x<=y&&x<=z?a:y<=z?b:c);
}
void bully_png_free(BullyPng *p){if(p){free(p->rgba);memset(p,0,sizeof *p);}}
int bully_png_decode(const unsigned char *input,size_t n,unsigned sample,BullyPng *out){
 static const unsigned char sig[]={137,80,78,71,13,10,26,10};
 if(!out)return -1;
 memset(out,0,sizeof *out);
 if(!input||n<45||n>MAX_BYTES||memcmp(input,sig,8)||(sample!=1&&sample!=2&&sample!=4))return -1;
 unsigned char *idat=malloc(n),*raw=NULL,*pixels=NULL;
 size_t pos=8,zlen=0;uint32_t w=0,h=0;int ended=0,seen=0,closed=0,rc=-1;
 if(!idat)return -1;
 while(n-pos>=12){
  uint32_t len=be(input+pos);const unsigned char *type=input+pos+4,*data=type+4;
  if((size_t)len>n-pos-12)goto done;
  if((uint32_t)PNG_CRC(0,type,len+4)!=be(data+len))goto done;
  if(!memcmp(type,"IHDR",4)){
   if(pos!=8||len!=13)goto done;
   w=be(data);h=be(data+4);
   if(!w||!h||w>MAX_SIDE||h>MAX_SIDE||data[8]!=8||data[9]!=6||data[10]||data[11]||data[12])goto done;
  }else if(!w)goto done;
  else if(!memcmp(type,"IDAT",4)){
   if(closed||len>n-zlen)goto done;
   memcpy(idat+zlen,data,len);zlen+=len;seen=1;
  }else if(!memcmp(type,"IEND",4)){
   if(len||!seen||pos+12!=n)goto done;
   ended=1;break;
  }else{
   if(seen)closed=1;
   if(!(type[0]&32)&&memcmp(type,"PLTE",4))goto done;
  }
  pos+=12+(size_t)len;
 }
 if(!ended||!zlen)goto done;
 size_t row=(size_t)w*4,rawlen=(row+1)*h;
 if(rawlen>MAX_BYTES)goto done;
 raw=malloc(rawlen);if(!raw)goto done;
 PngLen dest=(PngLen)rawlen;
 if(PNG_UNCOMPRESS(raw,&dest,idat,(PngLen)zlen)!=0||dest!=rawlen)goto done;
 for(uint32_t y=0;y<h;y++){
  unsigned char *p=raw+(row+1)*y+1,*prev=y?p-row-1:NULL;
  unsigned filter=p[-1];if(filter>4)goto done;
  for(size_t x=0;x<row;x++){
   int a=x>=4?p[x-4]:0,b=prev?prev[x]:0,c=prev&&x>=4?prev[x-4]:0;
   unsigned v=filter==1?a:filter==2?b:filter==3?(a+b)/2:filter==4?paeth(a,b,c):0;
   p[x]=(unsigned char)(p[x]+v);
  }
 }
 uint32_t ow=(w+sample-1)/sample,oh=(h+sample-1)/sample;
 size_t bytes=(size_t)ow*oh*4;
 pixels=malloc(bytes);if(!pixels)goto done;
 /* Match the atlas downsample mode without retaining a full decoded buffer. */
 for(uint32_t y=0;y<oh;y++)for(uint32_t x=0;x<ow;x++)
  memcpy(pixels+((size_t)y*ow+x)*4,raw+(row+1)*(y*sample)+1+(size_t)x*sample*4,4);
 out->w=ow;out->h=oh;out->bytes=bytes;out->rgba=pixels;pixels=NULL;rc=0;
 done:
 free(idat);free(raw);free(pixels);return rc;
}
