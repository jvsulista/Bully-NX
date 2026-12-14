/* Text measurement for the original HAL labels. Use real local font assets
 * from the known APK, not a fabricated fixed glyph width. Android's system
 * default is unavailable: use the local Helvetica medium as an adaptation.
 * No shaping, bidi, Android TextView padding or pixel-identical metrics yet.
 * stb_truetype is restricted to the inspected local asset sizes and CRCs. */
#include "bully_hal_measure.h"
#include "bully_hal_render.h"
#include "bully_assets.h"
#include "dcr_path.h"
#include "util.h"
#include <miniz/miniz.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include "third_party/stb_truetype.h"
typedef struct {const char *name;unsigned size;uint32_t crc;} FontSpec;
static const FontSpec fonts[]={
 {"HELVETICANEUELTCYR-LIGHTCN.TTF",84596,0xb09ebc1c},
 {"HELVETICANEUELTCOM-MDCN.TTF",155696,0xb3dfbc82},
 {"BRADLEYHANDITCTTBOLD.TTF",143436,0x3a9b5640},
 {"GTALICENSE-REGULAR.TTF",39512,0xc6cbc08c},
 {"HELVETICANEUELTCOM-MD.TTF",142416,0xa436db1f},
 {"HELVETICANEUELT-MEDIUMCOND.TTF",68252,0xae7c7f43},
 {"HELVETICANEUELTCYR-MDCOND.TTF",73876,0x867fea69},
 {"PRICEDOWNGTAVINT.TTF",52888,0xcd31a35c},
 {"HELVETICANEUELTW1G-ROMAN.OTF",103592,0x30b36f4e},
 {"ChaletComprime-CologneSixty.otf",77628,0x07b6118c},
 {"HELVETICANEUELT-LIGHTCOND.TTF",78488,0xa3cf278b}
};
#define NFONTS (sizeof fonts/sizeof fonts[0])
static unsigned char *loaded[NFONTS];
static stbtt_fontinfo infos[NFONTS];
static stbtt_fontinfo *font(unsigned i){
 if(i>=NFONTS)return NULL;
 if(loaded[i])return &infos[i];
 char path[128];snprintf(path,sizeof path,"Fonts/%s",fonts[i].name);
 void *asset=bully_asset_open_apk(dcr_apk_path(),path,2);if(!asset)return NULL;
 unsigned char *p=NULL;
 if(b_AAsset_getLength(asset)==(int32_t)fonts[i].size){
  p=malloc(fonts[i].size);
  if(p&&(b_AAsset_read(asset,p,fonts[i].size)!=(int)fonts[i].size||
     (uint32_t)mz_crc32(0,p,fonts[i].size)!=fonts[i].crc||
     !stbtt_InitFont(&infos[i],p,0))){free(p);p=NULL;}
 }
 b_AAsset_close(asset);
 if(!p)return NULL;
 loaded[i]=p;debugPrintf("[hal-font] loaded local font %s\n",fonts[i].name);log_flush_ring();return &infos[i];
}
static unsigned next_cp(const unsigned char **s){
 const unsigned char *p=*s;unsigned c=*p++;
 if(c>=0xc2&&c<=0xf4){
  unsigned n=c<0xe0?1:c<0xf0?2:3;
  c&=n==1?31:n==2?15:7;
  while(n--){if(!*p||(*p&0xc0)!=0x80){*s=p;return 0xfffd;}c=(c<<6)|(*p++&63);}
 }else if(c>=128)c=0xfffd;
 *s=p;return c;
}
int bully_hal_measure(JObj *o,int wrap,int *w,int *h){
 if(!o||!w||!h)return -1;
 JObj *text=jni_get_field(o,"text").l,*file=jni_get_field(o,"fontFile").l;
 const char *str=jni_utf(text),*name=jni_utf(file);
 unsigned idx=4;
 for(unsigned i=0;i<NFONTS;i++)if(!strcmp(name,fonts[i].name)){idx=i;break;}
 stbtt_fontinfo *f=font(idx);if(!f&&idx!=4)f=font(4);if(!f)return -1;
 float size=jni_get_field(o,"sizeFromHal").f;
 if(!isfinite(size)||size<=0)size=14;
 if(size>1024)size=1024;
 float scale=stbtt_ScaleForMappingEmToPixels(f,size);
 int asc,desc,gap;stbtt_GetFontVMetrics(f,&asc,&desc,&gap);
 float lineh=fmaxf(1.0f,(asc-desc+gap)*scale);
 float limit=jni_get_field(o,"width").f;
 if(!isfinite(limit)||limit<=0||limit>1000000)limit=600;
 float line=0,maximum=0;unsigned lines=1,last=0;
 const unsigned char *p=(const unsigned char*)str;
 for(unsigned count=0;*p&&count<16384;count++){
  unsigned cp=next_cp(&p);if(cp=='\r')continue;
  if(cp=='\n'){maximum=fmaxf(maximum,line);line=0;last=0;lines++;continue;}
  int adv,lsb;stbtt_GetCodepointHMetrics(f,(int)cp,&adv,&lsb);
  float extra=(adv+(last?stbtt_GetCodepointKernAdvance(f,(int)last,(int)cp):0))*scale;
  if(wrap&&line>0&&line+extra>limit){maximum=fmaxf(maximum,line);line=0;last=0;lines++;extra=adv*scale;}
  line+=extra;last=cp;
 }
 maximum=fmaxf(maximum,line);
 *w=wrap?(int)ceilf(limit):(int)ceilf(fminf(maximum,1000000));
 *h=(int)ceilf(fminf(lines*lineh,1000000));
 return 0;
}

/* Draw actual font glyphs; input fields never expose a stored password. */
void bully_hal_draw_text(JObj *o,float x,float y,float w,float h,float opacity){
 JObj *text=jni_get_field(o,"text").l,*file=jni_get_field(o,"fontFile").l;
 const char *str=jni_utf(text);
 if(!*str)str=jni_utf(jni_get_field(o,"watermark").l);
 if(!*str)return;
 unsigned idx=4;const char *name=jni_utf(file);
 for(unsigned i=0;i<NFONTS;i++)if(!strcmp(name,fonts[i].name)){idx=i;break;}
 stbtt_fontinfo *f=font(idx);if(!f&&idx!=4)f=font(4);if(!f)return;
 float size=jni_get_field(o,"sizeFromHal").f;if(!isfinite(size)||size<=0)size=14;
 size=fminf(size,128);float scale=stbtt_ScaleForMappingEmToPixels(f,size);
 int asc,desc,gap;stbtt_GetFontVMetrics(f,&asc,&desc,&gap);
 float lineh=fmaxf(1,(asc-desc+gap)*scale),base=y+asc*scale,pen=x;
 unsigned color=(unsigned)jni_get_field(o,"textColour").i,last=0;
 int password=jni_get_field(o,"passwordInput").i&&text&&*jni_utf(text);
 const unsigned char *p=(const unsigned char*)str;
 for(unsigned count=0;*p&&count<2048;count++){
  unsigned cp=next_cp(&p);if(password)cp='*';
  if(cp=='\r')continue;
  if(cp=='\n'){pen=x;base+=lineh;last=0;continue;}
  int adv,lsb;stbtt_GetCodepointHMetrics(f,(int)cp,&adv,&lsb);
  float k=last?stbtt_GetCodepointKernAdvance(f,(int)last,(int)cp)*scale:0;
  if(pen>x&&pen+k+adv*scale>x+w){pen=x;base+=lineh;k=0;}
  if(base-asc*scale>=y+h)break;
  pen+=k;
  int gw,gh,gx,gy;unsigned char *bitmap=stbtt_GetCodepointBitmap(f,scale,scale,(int)cp,&gw,&gh,&gx,&gy);
  if(bitmap){bully_hal_render_glyph(bitmap,gw,gh,pen+gx,base+gy,color,opacity);stbtt_FreeBitmap(bitmap,NULL);}
  pen+=adv*scale;last=cp;
 }
}
