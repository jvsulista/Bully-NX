/* Port-side implementation of the NvEventQueueActivity EGL callbacks.
 * Uses the actual EGL10 bridge, one Switch window, and real driver results.
 * No initialization/authorization result is synthesized. */
#include "bully_activity_gl.h"
#include "bully_hal_render.h"
#include "rt_window.h"
#include "util.h"
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <string.h>
#include <stdint.h>

#define NV "com/nvidia/devtech/NvEventQueueActivity"
#define E "javax/microedition/khronos/egl/"
#define D "L" E "EGLDisplay;"
#define C "L" E "EGLConfig;"
#define X "L" E "EGLContext;"
#define S "L" E "EGLSurface;"
#define H "android/view/SurfaceHolder"

static JObj *field(JObj *o,const char *n){return jni_get_field(o,n).l;}
static void obj(JObj *o,const char *n,JObj *v){jni_set_field(o,n,jv_l(v),1);}
static void num(JObj *o,const char *n,int v){jni_set_field(o,n,jv_i(v),0);}
static int value(JObj *o,const char *n){return jni_get_field(o,n).i;}
static jvalue call(JObj *o,const char *name,const char *sig,const jvalue *a){
 if(!o)return jv_none();
 return jni_call(o,jni_method(o->cls,name,sig,0),a);
}
static JObj *array(const int32_t *data,int n){
 JObj *o=jni_array('I',n);
 if(!o||!o->a.data){jni_release(o);return NULL;}
 if(data)memcpy(o->a.data,data,(size_t)n*4);
 return o;
}
int bully_activity_prepare_view(JObj *a){
 if(!a||!jni_is(a,NV)||!nwindowIsValid(nwindowGetDefault()))return -1;
 if(field(a,"view"))return -1;
 JObj *v=jni_new(NV "$gSurfaceView"),*h=jni_new(H);
 if(!v||!h){jni_release(v);jni_release(h);return -1;}
 /* Host window exists, but original Bully postpones setContentView.
  * Keep cachedSurfaceHolder unset until the real view is attached. */
 obj(v,"bullyHolder",h);obj(a,"view",v);obj(a,"holder",h);
 num(a,"delaySetContentView",1);
 num(a,"supportPauseResume",1);
 num(a,"GetGLExtensions",0);
 num(a,"noVidSurface",1);
 num(a,"redSize",5);num(a,"greenSize",6);num(a,"blueSize",5);
 num(a,"alphaSize",0);num(a,"stencilSize",0);
 jni_release(v);jni_release(h);
 return 0;
}
jvalue bully_j_surface_holder(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;(void)m;
 JObj *h=field(o,"bullyHolder");return jv_l(h?jni_retain(h):NULL);
}
jvalue bully_j_content_view(JObj *o,const jvalue *a,const JMethod *m){
 (void)m;
 if(o&&jni_is(o,NV)&&a&&a[0].l&&a[0].l==field(o,"bullyRootLayout")&&
    jni_is(a[0].l,"com/rockstargames/hal/ContainerLayout")&&nwindowIsValid(nwindowGetDefault())){
  obj(o,"bullyContentView",a[0].l);
  debugPrintf("[activity-gl] HAL root layout associated with window (overlay draw pending)\n");log_flush_ring();
  return jv_none();
 }
 if(!jni_is(o,NV)||!a||!a[0].l||a[0].l!=field(o,"view")||
    !nwindowIsValid(nwindowGetDefault())){
  jni_throw("java/lang/IllegalArgumentException","Unsupported content view");return jv_none();
 }
 JObj *h=field(o,"holder");
 if(!h){jni_throw("java/lang/IllegalStateException","Missing SurfaceHolder");return jv_none();}
 /* Association only: no synthetic surfaceCreated, native init or resume.
  * Those are separate steps in the original lifecycle. */
 bully_hal_render_stop();
 num(h,"bullyHostWindow",1);obj(o,"cachedSurfaceHolder",h);
 int w,hgt;dcr_window_size(&w,&hgt);
 num(o,"surfaceWidth",w);num(o,"surfaceHeight",hgt);
 debugPrintf("[activity-gl] content view associated with actual host window %dx%d\n",w,hgt);
 log_flush_ring();return jv_none();
}
static int current(JObj *o,int bind){
 JObj *e=field(o,"egl"),*d=field(o,"eglDisplay"),*s=field(o,"eglSurface"),*x=field(o,"eglContext");
 if(!d||(bind&&(!s||!x)))return 0;
 jvalue args[]={jv_l(d),jv_l(bind?s:NULL),jv_l(bind?s:NULL),jv_l(bind?x:NULL)};
 return call(e,"eglMakeCurrent","(" D S S X ")Z",args).z;
}
static int destroy_surface(JObj *o){
 JObj *e=field(o,"egl"),*d=field(o,"eglDisplay"),*s=field(o,"eglSurface");
 if(!s)return 1;
 if(!current(o,0))return 0;
 jvalue a[]={jv_l(d),jv_l(s)};
 if(!call(e,"eglDestroySurface","(" D S ")Z",a).z)return 0;
 obj(o,"eglSurface",NULL);num(o,"viewIsActive",0);return 1;
}
static int cleanup(JObj *o){
 if(!destroy_surface(o))return 0;
 JObj *e=field(o,"egl"),*d=field(o,"eglDisplay"),*x=field(o,"eglContext");
 if(x){jvalue a[]={jv_l(d),jv_l(x)};if(!call(e,"eglDestroyContext","(" D X ")Z",a).z)return 0;}
 obj(o,"eglContext",NULL);
 if(d){jvalue a[]={jv_l(d)};if(!call(e,"eglTerminate","(" D ")Z",a).z)return 0;}
 obj(o,"eglDisplay",NULL);obj(o,"eglConfig",NULL);obj(o,"egl",NULL);obj(o,"gl",NULL);
 return 1;
}
static int init_context(JObj *o,int version,int depth){
 if((version!=2&&version!=3)||depth<0||depth>32)return 0;
 if(field(o,"eglContext"))return 1;
 JObj *e=jni_singleton(E "EGL10"),*d=NULL,*configs=NULL,*count=NULL,*attr=NULL,*ca=NULL,*ctx=NULL;
 int ok=0;
 jvalue arg[]={jv_l(NULL)};
 d=call(e,"eglGetDisplay","(Ljava/lang/Object;)" D,arg).l;
 if(!d)goto done;
 obj(o,"egl",e);obj(o,"eglDisplay",d);
 jvalue ini[]={jv_l(d),jv_l(NULL)};
 if(!call(e,"eglInitialize","(" D "[I)Z",ini).z)goto done;
 int32_t list[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,version==3?0x40:EGL_OPENGL_ES2_BIT,
 EGL_RED_SIZE,value(o,"redSize"),EGL_GREEN_SIZE,value(o,"greenSize"),EGL_BLUE_SIZE,value(o,"blueSize"),
 EGL_ALPHA_SIZE,value(o,"alphaSize"),EGL_STENCIL_SIZE,value(o,"stencilSize"),EGL_DEPTH_SIZE,depth,EGL_NONE};
 int32_t ctxattrs[]={EGL_CONTEXT_CLIENT_VERSION,version,EGL_NONE};
 attr=array(list,(int)(sizeof list/4));ca=array(ctxattrs,3);count=array(NULL,1);
 configs=jni_array('L',64);
 if(!attr||!ca||!count||!configs||!configs->a.data)goto done;
 jvalue choose[]={jv_l(d),jv_l(attr),jv_l(configs),jv_i(64),jv_l(count)};
 if(!call(e,"eglChooseConfig","(" D "[I[" C "I[I)Z",choose).z)goto done;
 int n=((int32_t*)count->a.data)[0];if(n>64)n=64;
 JObj **items=configs->a.data;
 for(int i=0;i<n;i++){
  if(!items[i])continue;
  jvalue cr[]={jv_l(d),jv_l(items[i]),jv_l(NULL),jv_l(ca)};
  ctx=call(e,"eglCreateContext","(" D C X "[I)" X,cr).l;
  if(ctx){obj(o,"eglConfig",items[i]);obj(o,"eglContext",ctx);ok=1;break;}
 }
 done:
 if(!ok)cleanup(o);
 jni_release(ctx);jni_release(configs);jni_release(count);jni_release(attr);jni_release(ca);jni_release(d);
 return ok;
}
static int create_surface(JObj *o,JObj *h){
 if(!h||h!=field(o,"cachedSurfaceHolder")||!value(h,"bullyHostWindow"))return 0;
 if(field(o,"eglSurface"))return 1;
 JObj *e=field(o,"egl"),*d=field(o,"eglDisplay"),*c=field(o,"eglConfig");
 if(!d||!c||!field(o,"eglContext"))return 0;
 jvalue args[]={jv_l(d),jv_l(c),jv_l(h),jv_l(NULL)};
 JObj *s=call(e,"eglCreateWindowSurface","(" D C "Ljava/lang/Object;[I)" S,args).l;
 if(!s)return 0;
 obj(o,"eglSurface",s);jni_release(s);
 int ok=0;JObj *out=array(NULL,1);
 if(!out)goto done;
 jvalue query[]={jv_l(d),jv_l(s),jv_i(EGL_WIDTH),jv_l(out)};
 if(!call(e,"eglQuerySurface","(" D S "I[I)Z",query).z)goto done;
 int w=((int32_t*)out->a.data)[0];query[2]=jv_i(EGL_HEIGHT);
 if(!call(e,"eglQuerySurface","(" D S "I[I)Z",query).z)goto done;
 int hgt=((int32_t*)out->a.data)[0];
 if(w<=0||hgt<=0||!current(o,1))goto done;
 num(o,"surfaceWidth",w);num(o,"surfaceHeight",hgt);
 /* Read actual driver strings only with a current context. */
 const struct {GLenum key;const char *name;} props[]={{GL_VENDOR,"glVendor"},{GL_RENDERER,"glRenderer"},{GL_VERSION,"glVersion"},{GL_EXTENSIONS,"glExtensions"}};
 for(unsigned i=0;i<sizeof props/sizeof props[0];i++){
  const GLubyte *str=glGetString(props[i].key);
  if(str){JObj *v=jni_str((const char*)str);obj(o,props[i].name,v);jni_release(v);}
 }
 num(o,"HasGLExtensions",field(o,"glExtensions")!=NULL);
 if(!current(o,0))goto done;
 num(o,"viewIsActive",1);num(o,"SwapBufferSkip",1);ok=1;
 debugPrintf("[activity-gl] real EGL surface created %dx%d\n",w,hgt);log_flush_ring();
 done:
 jni_release(out);if(!ok)destroy_surface(o);return ok;
}
jvalue bully_j_activity_gl(JObj *o,const jvalue *a,const JMethod *m){
 if(!o||!jni_is(o,NV))return jv_none();
 const char *n=m->name;
 if(!strcmp(n,"getSupportPauseResume"))return jv_z(value(o,"supportPauseResume")!=0);
 if(!strcmp(n,"GetDepthBits"))return jv_i(16); /* original DEX returns 16 */
 if(!strcmp(n,"getSurfaceWidth"))return jv_i(value(o,"surfaceWidth"));
 if(!strcmp(n,"getSurfaceHeight"))return jv_i(value(o,"surfaceHeight"));
 if(!strcmp(n,"initEGL"))return jv_z(a&&init_context(o,a[0].i,a[1].i));
 if(!strcmp(n,"InitEGLAndGLES2")){
  JObj *h=field(o,"cachedSurfaceHolder");
  if(!h||!value(h,"bullyHostWindow"))return jv_z(0);
  if(!field(o,"eglContext")){
   int ok=a&&a[0].i>=3&&init_context(o,3,24);
   if(!ok)ok=init_context(o,2,16);
   if(!ok)return jv_z(0);
  }
  return jv_z(create_surface(o,h));
 }
 if(!strcmp(n,"createEGLSurface"))return jv_z(a&&create_surface(o,a[0].l));
 if(!strcmp(n,"makeCurrent"))return jv_z(current(o,1));
 if(!strcmp(n,"unMakeCurrent"))return jv_z(current(o,0));
 if(!strcmp(n,"swapBuffers")){
  /* Never report a successful presented frame without an actual swap. */
  JObj *e=field(o,"egl"),*d=field(o,"eglDisplay"),*s=field(o,"eglSurface");
  if(!d||!s||eglGetCurrentContext()==EGL_NO_CONTEXT)return jv_z(0);
  jvalue args[]={jv_l(d),jv_l(s)};
  return call(e,"eglSwapBuffers","(" D S ")Z",args);
 }
 if(!strcmp(n,"destroyEGLSurface")||!strcmp(n,"cleanupEGL")){
  int ok=!strcmp(n,"cleanupEGL")?cleanup(o):destroy_surface(o);
  if(!ok)jni_throw("java/lang/IllegalStateException","EGL teardown failed");
  return jv_none();
 }
 return jv_none();
}
