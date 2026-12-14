/* Java EGL10 bridge to real Mesa EGL on the Switch. No synthetic frames. */
#include "bully_java_egl.h"
#include "bully_egl_attrs.h"
#include "gl_layer.h"
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#define P "javax/microedition/khronos/egl/"
#define D P "EGLDisplay"
#define C P "EGLConfig"
#define X P "EGLContext"
#define S P "EGLSurface"
#define TOKEN 0x45474c31
static __thread EGLint pending_error=EGL_SUCCESS;
extern EGLDisplay b_eglGetDisplay(EGLNativeDisplayType);
extern EGLBoolean b_eglInitialize(EGLDisplay,EGLint*,EGLint*);
extern EGLBoolean b_eglChooseConfig(EGLDisplay,const EGLint*,EGLConfig*,EGLint,EGLint*);
extern EGLBoolean b_eglGetConfigAttrib(EGLDisplay,EGLConfig,EGLint,EGLint*);
extern EGLContext b_eglCreateContext(EGLDisplay,EGLConfig,EGLContext,const EGLint*);
extern EGLSurface b_eglCreateWindowSurface(EGLDisplay,EGLConfig,EGLNativeWindowType,const EGLint*);
extern EGLBoolean b_eglMakeCurrent(EGLDisplay,EGLSurface,EGLSurface,EGLContext);
extern EGLBoolean b_eglQuerySurface(EGLDisplay,EGLSurface,EGLint,EGLint*);
extern EGLBoolean b_eglSwapBuffers(EGLDisplay,EGLSurface);
static JObj *wrap(const char *cls,void *h){
 if(!h)return NULL;
 JObj *o=jni_new(cls);
 if(o){o->p=h;o->v[0]=TOKEN;}
 return o;
}
static void *handle(JObj *o,const char *cls){
 return o&&jni_is(o,cls)&&o->v[0]==TOKEN?o->p:NULL;
}
static int32_t *ints(JObj *o,size_t min){
 return o&&o->kind==JK_ARRAY&&o->a.elem=='I'&&o->a.len>=0&&(size_t)o->a.len>=min&&o->a.data?(int32_t*)o->a.data:NULL;
}
static int attrs(JObj *o,const EGLint **out){
 *out=NULL;if(!o)return 1;
 int32_t *p=ints(o,1);
 if(!p||!bully_egl_attrs_valid(p,(size_t)o->a.len))return 0;
 *out=(const EGLint*)p;return 1;
}
static jvalue error(EGLint e){pending_error=e;return jv_none();}
static jvalue boolean(EGLBoolean r){
 if(!r){EGLint e=eglGetError();pending_error=e==EGL_SUCCESS?EGL_BAD_ACCESS:e;}
 return jv_z(r==EGL_TRUE);
}
static jvalue object(const char *cls,void *p){
 if(!p){EGLint e=eglGetError();pending_error=e==EGL_SUCCESS?EGL_BAD_ALLOC:e;return jv_l(NULL);}
 JObj *o=wrap(cls,p);if(!o)pending_error=EGL_BAD_ALLOC;
 return jv_l(o);
}
jvalue bully_j_egl_constant(JObj *o,const JField *f){
 (void)o;
 /* EGL_DEFAULT_DISPLAY is represented by a dedicated token; no-handle
  * constants are null, also accepted by eglMakeCurrent for unbinding. */
 if(!strcmp(f->name,"EGL_DEFAULT_DISPLAY"))return jv_l(jni_singleton("java/lang/Object"));
 return jv_l(NULL);
}
jvalue bully_j_egl(JObj *self,const jvalue *a,const JMethod *m){
 const char *n=m->name;
 if(!strcmp(n,"getEGL"))return jv_l(jni_singleton(P "EGL10"));
 if(!strcmp(n,"getGL")){
  EGLContext x=(EGLContext)handle(self,X);
  if(!x||eglGetCurrentContext()!=x)return jv_l(NULL);
  return jv_l(jni_singleton("javax/microedition/khronos/opengles/GL11"));
 }
 if(!strcmp(n,"glGetString")){
  if(!a||eglGetCurrentContext()==EGL_NO_CONTEXT)return jv_l(NULL);
  const GLubyte *s=glGetString((GLenum)a[0].i);
  return jv_l(s?jni_str((const char*)s):NULL);
 }
 if(!strcmp(n,"eglGetError")){
  EGLint e=pending_error;pending_error=EGL_SUCCESS;
  return jv_i(e==EGL_SUCCESS?eglGetError():e);
 }
 if(!a)return error(EGL_BAD_PARAMETER);
 if(!strcmp(n,"eglGetDisplay")){
  if(a[0].l&&a[0].l!=jni_singleton("java/lang/Object"))return error(EGL_BAD_PARAMETER);
  return object(D,(void*)b_eglGetDisplay(EGL_DEFAULT_DISPLAY));
 }
 EGLDisplay d=(EGLDisplay)handle(a[0].l,D);
 if(!d)return error(EGL_BAD_DISPLAY);
 if(!strcmp(n,"eglInitialize")){
  int32_t *out=a[1].l?ints(a[1].l,2):NULL;
  if(a[1].l&&!out)return error(EGL_BAD_PARAMETER);
  EGLint major=0,minor=0;EGLBoolean r=b_eglInitialize(d,&major,&minor);
  if(r&&out){out[0]=major;out[1]=minor;}return boolean(r);
 }
 if(!strcmp(n,"eglTerminate")){
  EGLBoolean r=eglTerminate(d);if(r)((JObj*)a[0].l)->p=NULL;
  return boolean(r);
 }
 if(!strcmp(n,"eglChooseConfig")){
  const EGLint *list;int32_t *count=ints(a[4].l,1);JObj *out=a[2].l;int cap=a[3].i;
  if(!count||cap<0||cap>128||!attrs(a[1].l,&list)||
     (out&&(out->kind!=JK_ARRAY||out->a.elem!='L'||out->a.len<cap||(cap&&!out->a.data))))return error(EGL_BAD_PARAMETER);
  EGLConfig configs[128];EGLint num=0;
  EGLBoolean r=b_eglChooseConfig(d,list,out?configs:NULL,out?cap:0,&num);
  if(!r)return boolean(r);
  if(num<0)return error(EGL_BAD_ACCESS);
  if(out){
   int limit=num<cap?num:cap;JObj **p=out->a.data;
   for(int i=0;i<limit;i++){
    JObj *cfg=wrap(C,(void*)configs[i]);if(!cfg)return error(EGL_BAD_ALLOC);
    jni_release(p[i]);p[i]=cfg;
   }
  }
  count[0]=num;return jv_z(1);
 }
 if(!strcmp(n,"eglMakeCurrent")){
  EGLSurface draw=(EGLSurface)handle(a[1].l,S),read=(EGLSurface)handle(a[2].l,S);
  EGLContext x=(EGLContext)handle(a[3].l,X);
  if((a[1].l&&!draw)||(a[2].l&&!read)||(a[3].l&&!x))return error(EGL_BAD_PARAMETER);
  return boolean(b_eglMakeCurrent(d,draw,read,x));
 }
 if(!strcmp(n,"eglDestroySurface")||!strcmp(n,"eglSwapBuffers")||!strcmp(n,"eglQuerySurface")){
  EGLSurface s=(EGLSurface)handle(a[1].l,S);if(!s)return error(EGL_BAD_SURFACE);
  if(!strcmp(n,"eglSwapBuffers"))return boolean(b_eglSwapBuffers(d,s));
  if(!strcmp(n,"eglDestroySurface")){
   EGLBoolean r=eglDestroySurface(d,s);if(r)((JObj*)a[1].l)->p=NULL;return boolean(r);
  }
  int32_t *out=ints(a[3].l,1);if(!out)return error(EGL_BAD_PARAMETER);
  return boolean(b_eglQuerySurface(d,s,a[2].i,(EGLint*)out));
 }
 if(!strcmp(n,"eglDestroyContext")){
  EGLContext x=(EGLContext)handle(a[1].l,X);if(!x)return error(EGL_BAD_CONTEXT);
  EGLBoolean r=eglDestroyContext(d,x);if(r)((JObj*)a[1].l)->p=NULL;return boolean(r);
 }
 EGLConfig c=(EGLConfig)handle(a[1].l,C);if(!c)return error(EGL_BAD_CONFIG);
 if(!strcmp(n,"eglGetConfigAttrib")){
  int32_t *out=ints(a[3].l,1);if(!out)return error(EGL_BAD_PARAMETER);
  return boolean(b_eglGetConfigAttrib(d,c,a[2].i,(EGLint*)out));
 }
 const EGLint *list;if(!attrs(a[3].l,&list))return error(EGL_BAD_ATTRIBUTE);
 if(!strcmp(n,"eglCreateContext")){
  EGLContext x=(EGLContext)handle(a[2].l,X);
  if(a[2].l&&!x)return error(EGL_BAD_CONTEXT);
  return object(X,(void*)b_eglCreateContext(d,c,x,list));
 }
 if(!strcmp(n,"eglCreateWindowSurface")){
  /* Only an actual port-associated holder may be used for the single host
   * window; don't accept arbitrary Java objects as a valid native window. */
  JObj *holder=a[2].l;
  if(!holder||!jni_is(holder,"android/view/SurfaceHolder")||!jni_get_field(holder,"bullyHostWindow").z)
   return error(EGL_BAD_NATIVE_WINDOW);
  return object(S,(void*)b_eglCreateWindowSurface(d,c,(EGLNativeWindowType)0,list));
 }
 return error(EGL_BAD_PARAMETER);
}
