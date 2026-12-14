#include "bully_png.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <zlib.h>
static void be(unsigned char *p,unsigned n){p[0]=n>>24;p[1]=n>>16;p[2]=n>>8;p[3]=n;}
static size_t chunk(unsigned char *p,const char *t,const unsigned char *d,unsigned n){
 be(p,n);memcpy(p+4,t,4);if(n)memcpy(p+8,d,n);be(p+8+n,crc32(0,p+4,n+4));return n+12;
}
int main(void){
 unsigned char b[256]={137,80,78,71,13,10,26,10},header[13]={0,0,0,2,0,0,0,2,8,6,0,0,0};
 unsigned char raw[]={1,10,20,30,255,30,30,30,0,2,1,2,3,0,2,3,4,0},z[128];
 uLongf len=sizeof z;assert(compress(z,&len,raw,sizeof raw)==0);
 size_t n=8;n+=chunk(b+n,"IHDR",header,13);n+=chunk(b+n,"IDAT",z,(unsigned)len);n+=chunk(b+n,"IEND",NULL,0);
 BullyPng p;assert(!bully_png_decode(b,n,1,&p));
 unsigned char expected[]={10,20,30,255,40,50,60,255,11,22,33,255,42,53,64,255};
 assert(p.w==2&&p.h==2&&p.bytes==16&&!memcmp(p.rgba,expected,16));bully_png_free(&p);
 assert(!bully_png_decode(b,n,2,&p)&&p.w==1&&p.h==1&&!memcmp(p.rgba,expected,4));bully_png_free(&p);
 assert(bully_png_decode(b,n-1,1,&p));b[20]^=1;assert(bully_png_decode(b,n,1,&p));
 puts("RGBA PNG decode, filters, sampling, bounds and CRC tests passed");return 0;
}
