/* Experimental actual GLES2 presentation of the retained original HAL tree.
 * No synthetic screens, authentication result or 3D frames. All image and
 * font bytes come from the local APK. Context lifetime is owned by HAL main.
 * Release the window before handing it to the native game's SurfaceView. */
#include "bully_hal_render.h"
#include "bully_hal_affine.h"
#include "bully_hal_views.h"
#include "bully_hal_input.h"
#include "bully_assets.h"
#include "bully_png.h"
#include "dcr_path.h"
#include "rt_window.h"
#include "util.h"
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern EGLSurface b_eglCreateWindowSurface(EGLDisplay,EGLConfig,EGLNativeWindowType,const EGLint*);
static EGLDisplay display=EGL_NO_DISPLAY;
static EGLSurface surface=EGL_NO_SURFACE;
static EGLContext context=EGL_NO_CONTEXT;
static GLuint program,white,glyph;
static GLint pos,uv,color,sampler;
static int width,height,stopped;
static unsigned frames;
static HalAffine transform={1,0,0,1,0,0};
void bully_hal_render_matrix(HalAffine m){transform=m;}
static int last_drawn=-1;
static unsigned long long atlas_bytes,atlas_tick;
#define ATLAS_BUDGET (8ull*1024*1024)
#define MAX_ATLASES 12
typedef struct {char name[240];GLuint tex;int w,h;unsigned long long bytes,tick;} Tex;
static Tex atlases[MAX_ATLASES];
static unsigned atlas_count;
static GLuint shader(GLenum type,const char *source){
 GLuint s=glCreateShader(type);if(!s)return 0;
 glShaderSource(s,1,&source,NULL);glCompileShader(s);
 GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
 if(!ok){char log[256];GLsizei n=0;glGetShaderInfoLog(s,sizeof log,&n,log);debugPrintf("[hal-render] shader: %s\n",log);glDeleteShader(s);return 0;}
 return s;
}
static void texture_params(void){
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
}
static int start(void){
 if(stopped)return -1;
 if(context!=EGL_NO_CONTEXT)return 0;
 if(eglGetCurrentContext()!=EGL_NO_CONTEXT)return -1;
 dcr_window_size(&width,&height);if(width<=0||height<=0)return -1;
 display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
 EGLint n=0;EGLConfig cfg;
 const EGLint attrs[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
 const EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
 if(display==EGL_NO_DISPLAY||!eglInitialize(display,NULL,NULL)||!eglBindAPI(EGL_OPENGL_ES_API)||
    !eglChooseConfig(display,attrs,&cfg,1,&n)||n<1)goto fail;
 context=eglCreateContext(display,cfg,EGL_NO_CONTEXT,ca);if(context==EGL_NO_CONTEXT)goto fail;
 surface=b_eglCreateWindowSurface(display,cfg,(EGLNativeWindowType)nwindowGetDefault(),NULL);
 if(surface==EGL_NO_SURFACE||!eglMakeCurrent(display,surface,surface,context))goto fail;
 const char *vs="attribute vec2 p;attribute vec2 t;varying vec2 v;void main(){gl_Position=vec4(p,0.,1.);v=t;}";
 const char *fs="precision mediump float;varying vec2 v;uniform sampler2D s;uniform vec4 c;void main(){gl_FragColor=texture2D(s,v)*c;}";
 GLuint a=shader(GL_VERTEX_SHADER,vs),b=shader(GL_FRAGMENT_SHADER,fs);
 if(!a||!b){if(a)glDeleteShader(a);if(b)glDeleteShader(b);goto fail;}
 program=glCreateProgram();glAttachShader(program,a);glAttachShader(program,b);glLinkProgram(program);glDeleteShader(a);glDeleteShader(b);
 GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)goto fail;
 pos=glGetAttribLocation(program,"p");uv=glGetAttribLocation(program,"t");color=glGetUniformLocation(program,"c");sampler=glGetUniformLocation(program,"s");
 if(pos<0||uv<0||color<0||sampler<0)goto fail;
 unsigned char pixel[4]={255,255,255,255};glGenTextures(1,&white);glBindTexture(GL_TEXTURE_2D,white);texture_params();
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
 glGenTextures(1,&glyph);glBindTexture(GL_TEXTURE_2D,glyph);texture_params();
 glPixelStorei(GL_UNPACK_ALIGNMENT,1);
 eglSwapInterval(display,1);
 debugPrintf("[hal-render] actual GLES2 window ready %dx%d\n",width,height);log_flush_ring();return 0;
 fail:
 debugPrintf("[hal-render] EGL/shader startup failed: 0x%x\n",eglGetError());log_flush_ring();
 bully_hal_render_stop();return -1;
}
void bully_hal_render_stop(void){
 stopped=1;
 if(display==EGL_NO_DISPLAY)return;
 if(context!=EGL_NO_CONTEXT&&eglGetCurrentContext()==context){
  for(unsigned i=0;i<atlas_count;i++)glDeleteTextures(1,&atlases[i].tex);
  if(white)glDeleteTextures(1,&white);
  if(glyph)glDeleteTextures(1,&glyph);
  if(program)glDeleteProgram(program);
  eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
 }
 if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);
 if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);
 /* Do not terminate the shared EGL display: the native game may use it. */
 display=EGL_NO_DISPLAY;surface=EGL_NO_SURFACE;context=EGL_NO_CONTEXT;
 debugPrintf("[hal-render] released HAL window\n");log_flush_ring();
}
static void quad(GLuint tex,float x,float y,float w,float h,float u0,float v0,float u1,float v1,unsigned argb,float alpha){
 if(!tex||w<=0||h<=0||alpha<=0||!isfinite(x+y+w+h+alpha))return;
 float xs[4],ys[4];ha_point(transform,x,y,xs,ys);ha_point(transform,x+w,y,xs+1,ys+1);ha_point(transform,x,y+h,xs+2,ys+2);ha_point(transform,x+w,y+h,xs+3,ys+3);
 for(int i=0;i<4;i++){xs[i]=xs[i]*2/width-1;ys[i]=1-ys[i]*2/height;}
 float v[]={xs[0],ys[0],u0,v0,xs[1],ys[1],u1,v0,xs[2],ys[2],u0,v1,xs[3],ys[3],u1,v1};
 glBindTexture(GL_TEXTURE_2D,tex);
 glUniform4f(color,((argb>>16)&255)/255.f,((argb>>8)&255)/255.f,(argb&255)/255.f,((argb>>24)&255)/255.f*fminf(alpha,1));
 glVertexAttribPointer((GLuint)pos,2,GL_FLOAT,GL_FALSE,4*sizeof(float),v);
 glVertexAttribPointer((GLuint)uv,2,GL_FLOAT,GL_FALSE,4*sizeof(float),v+2);
 glDrawArrays(GL_TRIANGLE_STRIP,0,4);
}
void bully_hal_render_rect(float x,float y,float w,float h,unsigned argb,float opacity){
 quad(white,x,y,w,h,0,0,1,1,argb,opacity);
}
void bully_hal_render_clip(int x,int y,int w,int h){
 int r=x+w,b=y+h;if(x<0)x=0;if(y<0)y=0;if(r>width)r=width;if(b>height)b=height;
 if(r<x)r=x;if(b<y)b=y;glScissor(x,height-b,r-x,b-y);
}
static Tex *atlas(const char *name){
 if(!name||!*name||strlen(name)>=sizeof atlases[0].name||strchr(name,'/')||strchr(name,'\\')||strstr(name,".."))return NULL;
 for(unsigned i=0;i<atlas_count;i++)if(!strcmp(name,atlases[i].name)){atlases[i].tick=++atlas_tick;return &atlases[i];}
 char path[256];snprintf(path,sizeof path,"images/%s.png",name);
 void *a=bully_asset_open_apk(dcr_apk_path(),path,2);if(!a)return NULL;
 int n=b_AAsset_getLength(a);unsigned char *buf=n>0&&n<=16*1024*1024?malloc((size_t)n):NULL;BullyPng png={0};
 u64 total=0,used=0;
 unsigned sample=2;
 if(R_SUCCEEDED(svcGetInfo(&total,InfoType_TotalMemorySize,CUR_PROCESS_HANDLE,0))&&R_SUCCEEDED(svcGetInfo(&used,InfoType_UsedMemorySize,CUR_PROCESS_HANDLE,0))&&total>used&&total-used>=48ull*1024*1024)sample=1;
 int ok=buf&&b_AAsset_read(a,buf,(size_t)n)==n&&!bully_png_decode(buf,(size_t)n,sample,&png);
 /* PNG IHDR preserves exact logical dimensions for packed sprite UVs. */
 int original_w=0,original_h=0;
 if(ok&&n>=24){original_w=(int)((uint32_t)buf[16]<<24|(uint32_t)buf[17]<<16|(uint32_t)buf[18]<<8|buf[19]);original_h=(int)((uint32_t)buf[20]<<24|(uint32_t)buf[21]<<16|(uint32_t)buf[22]<<8|buf[23]);}
 b_AAsset_close(a);free(buf);if(!ok)return NULL;
 if(original_w<=0||original_h<=0||png.bytes>ATLAS_BUDGET){bully_png_free(&png);return NULL;}
 while(atlas_count&&(atlas_count>=MAX_ATLASES||atlas_bytes+png.bytes>ATLAS_BUDGET)){
  unsigned oldest=0;for(unsigned i=1;i<atlas_count;i++)if(atlases[i].tick<atlases[oldest].tick)oldest=i;
  glDeleteTextures(1,&atlases[oldest].tex);atlas_bytes-=atlases[oldest].bytes;
  atlases[oldest]=atlases[--atlas_count];
 }
 Tex *t=&atlases[atlas_count];memset(t,0,sizeof *t);glGenTextures(1,&t->tex);glBindTexture(GL_TEXTURE_2D,t->tex);texture_params();
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,png.w,png.h,0,GL_RGBA,GL_UNSIGNED_BYTE,png.rgba);
 t->w=original_w;t->h=original_h;t->bytes=png.bytes;t->tick=++atlas_tick;bully_png_free(&png);
 if(glGetError()!=GL_NO_ERROR){glDeleteTextures(1,&t->tex);memset(t,0,sizeof *t);return NULL;}
 strcpy(t->name,name);atlas_count++;atlas_bytes+=t->bytes;debugPrintf("[hal-render] uploaded original atlas %s %dx%d\n",name,t->w,t->h);log_flush_ring();return t;
}
void bully_hal_render_image(JObj *o,float x,float y,float w,float h,float opacity){
 if(!o||!jni_is(o,"com/rockstargames/hal/andImage"))return;
 Tex *t=atlas(jni_utf(jni_get_field(o,"atlasName").l));if(!t)return;
 int sx=jni_get_field(o,"x").i,sy=jni_get_field(o,"y").i,pw=jni_get_field(o,"packedWidth").i,ph=jni_get_field(o,"packedHeight").i;
 int ow=jni_get_field(o,"width").i,oh=jni_get_field(o,"height").i;
 if(sx<0||sy<0||pw<=0||ph<=0||pw>t->w||ph>t->h||sx>t->w-pw||sy>t->h-ph)return;
 if(ow<=0)ow=pw;if(oh<=0)oh=ph;
 float kx=w/ow,ky=h/oh;
 x+=jni_get_field(o,"offsetX").i*kx;y+=jni_get_field(o,"offsetY").i*ky;
 quad(t->tex,x,y,pw*kx,ph*ky,(float)sx/t->w,(float)sy/t->h,(float)(sx+pw)/t->w,(float)(sy+ph)/t->h,0xffffffffu,opacity);
}
void bully_hal_render_glyph(const unsigned char *pixels,int w,int h,float x,float y,unsigned argb,float opacity){
 if(!pixels||w<=0||h<=0||w>512||h>512)return;
 /* GLES2 ALPHA samples (0,0,0,a) on some drivers: use RGBA explicitly. */
 size_t n=(size_t)w*h;unsigned char *buf=malloc(n*4);if(!buf)return;
 for(size_t i=0;i<n;i++){buf[i*4]=buf[i*4+1]=buf[i*4+2]=255;buf[i*4+3]=pixels[i];}
 glBindTexture(GL_TEXTURE_2D,glyph);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,buf);free(buf);
 quad(glyph,x,y,w,h,0,0,1,1,argb,opacity);
}
int bully_hal_render_frame(void){
 if(stopped||!bully_hal_views_dirty())return 0;
 if(start())return -1;
 if(eglGetCurrentContext()!=context&&!eglMakeCurrent(display,surface,surface,context))return -1;
 glViewport(0,0,width,height);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
 glDisable(GL_SCISSOR_TEST);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
 glEnable(GL_SCISSOR_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 glUseProgram(program);glActiveTexture(GL_TEXTURE0);glUniform1i(sampler,0);
 glBindBuffer(GL_ARRAY_BUFFER,0);glEnableVertexAttribArray((GLuint)pos);glEnableVertexAttribArray((GLuint)uv);
 int drawn=bully_hal_views_draw(width,height);
 bully_hal_render_matrix(ha_identity());bully_hal_render_clip(0,0,width,height);bully_hal_cursor_draw();
 glDisableVertexAttribArray((GLuint)pos);glDisableVertexAttribArray((GLuint)uv);glDisable(GL_SCISSOR_TEST);
 if(!eglSwapBuffers(display,surface)){debugPrintf("[hal-render] swap failed 0x%x\n",eglGetError());log_flush_ring();return -1;}
 ++frames;
 if(frames==1||drawn!=last_drawn||frames%300==0){
  debugPrintf("[hal-render] actual HAL frame %u presented: %d view(s) traversed\n",frames,drawn);log_flush_ring();
 }
 last_drawn=drawn;
 return 0;
}

int bully_hal_render_active(void){return !stopped&&frames>0&&context!=EGL_NO_CONTEXT;}
