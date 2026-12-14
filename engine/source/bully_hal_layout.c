/* Layout state for Android HAL overlay geometry. It does not implement
 * Android Canvas drawing or dispatchDraw. Keep that distinction explicit. */
#include "bully_hal_layout.h"
#include "rt_window.h"
#include <math.h>
#include <stdint.h>
#include <limits.h>
#include <string.h>
#define LAYOUT "com/rockstargames/hal/ContainerLayout"
static JObj *field(JObj *o,const char *k){return jni_get_field(o,k).l;}
static void obj(JObj *o,const char *k,JObj *v){jni_set_field(o,k,jv_l(v),1);}
static void num(JObj *o,const char *k,int v){jni_set_field(o,k,jv_i(v),0);}
static void fp(JObj *o,const char *k,float v){jni_set_field(o,k,jv_f(v),0);}
static float f(JObj *o,const char *k){return jni_get_field(o,k).f;}
static void rect(JObj *r,float l,float t,float rr,float b){
 fp(r,"left",l);fp(r,"top",t);fp(r,"right",rr);fp(r,"bottom",b);
}
static int update(JObj *o){
 JObj *bounds=field(o,"boundsRect"),*trans=field(o,"transformedRect"),*params=field(o,"layoutParams");
 if(!bounds||!trans||!params)return -1;
 float l=f(bounds,"left"),t=f(bounds,"top"),r=f(bounds,"right"),b=f(bounds,"bottom");
 JObj *mat=field(o,"matrixValues");
 if(mat){
  if(mat->kind!=JK_ARRAY||mat->a.elem!='F'||mat->a.len!=9||!mat->a.data)return -1;
  const float *m=mat->a.data;float w=r-l,h=b-t;
  float xs[]={m[2]-l,m[0]*w+m[2]-l,m[1]*h+m[2]-l,m[0]*w+m[1]*h+m[2]-l};
  float ys[]={m[5]-t,m[3]*w+m[5]-t,m[4]*h+m[5]-t,m[3]*w+m[4]*h+m[5]-t};
  l=r=xs[0];t=b=ys[0];
  for(int i=1;i<4;i++){l=fminf(l,xs[i]);r=fmaxf(r,xs[i]);t=fminf(t,ys[i]);b=fmaxf(b,ys[i]);}
 }
 if(!isfinite(l)||!isfinite(t)||!isfinite(r)||!isfinite(b)||
    fabsf(l)>1000000||fabsf(t)>1000000||fabsf(r)>1000000||fabsf(b)>1000000||r<l||b<t)return -1;
 rect(trans,l,t,r,b);
 num(params,"x",(int)l);num(params,"y",(int)t);num(params,"width",(int)(r-l));num(params,"height",(int)(b-t));
 num(o,"layoutDirty",1);return 0;
}
JObj *bully_hal_layout_new(JObj *activity){
 if(!activity||!jni_is(activity,"android/app/Activity"))return NULL;
 JObj *o=jni_new(LAYOUT),*bounds=jni_new("android/graphics/RectF"),*trans=jni_new("android/graphics/RectF"),
 *offset=jni_new("android/graphics/PointF"),*params=jni_new("android/widget/AbsoluteLayout$LayoutParams");
 int w,h;dcr_window_size(&w,&h);
 if(!o||!bounds||!trans||!offset||!params||w<=0||h<=0){jni_release(o);o=NULL;goto done;}
 obj(o,"boundsRect",bounds);obj(o,"transformedRect",trans);obj(o,"transformOffset",offset);obj(o,"layoutParams",params);
 num(o,"canInvalidate",1);num(o,"clippingChildren",1);num(o,"backgroundColor",(int)0xff000000u);
 rect(bounds,0,0,(float)w,(float)h);
 if(update(o)){jni_release(o);o=NULL;}
 done:
 jni_release(bounds);jni_release(trans);jni_release(offset);jni_release(params);return o;
}
jvalue bully_j_hal_layout(JObj *o,const jvalue *a,const JMethod *m){
 if(!o||!jni_is(o,LAYOUT))return jv_none();
 const char *n=m->name;
 if(!strcmp(n,"getLayoutParams"))return jv_l(jni_retain(field(o,"layoutParams")));
 if(!strcmp(n,"getWidth"))return jni_get_field(field(o,"layoutParams"),"width");
 if(!strcmp(n,"getHeight"))return jni_get_field(field(o,"layoutParams"),"height");
 if(!strcmp(n,"setBounds")){
  if(!a||a[2].i<0||a[3].i<0||a[2].i>1000000||a[3].i>1000000)goto fail;
  rect(field(o,"boundsRect"),(float)a[0].i,(float)a[1].i,(float)a[0].i+a[2].i,(float)a[1].i+a[3].i);
 }else if(!strcmp(n,"setTransform")){
  if(!a)goto fail;
  for(int i=0;i<6;i++)if(!isfinite(a[i].f))goto fail;
  JObj *v=jni_array('F',9);if(!v||!v->a.data){jni_release(v);goto fail;}
  float p[]={a[0].f,a[2].f,a[4].f,a[1].f,a[3].f,a[5].f,0,0,1};
  memcpy(v->a.data,p,sizeof p);obj(o,"matrixValues",v);jni_release(v);
  JObj *offset=field(o,"transformOffset");fp(offset,"x",a[4].f);fp(offset,"y",a[5].f);
 }else if(!strcmp(n,"setClipChildren")){
  if(!a)goto fail;
  num(o,"clippingChildren",a[0].z!=0);num(o,"layoutDirty",1);return jv_none();
 }else if(!strcmp(n,"setBackgroundColor")){
  if(!a)goto fail;
  num(o,"backgroundColor",a[0].i);num(o,"layoutDirty",1);return jv_none();
 }else if(!strcmp(n,"invalidate")){
  num(o,"layoutDirty",1);return jv_none();
 }else if(strcmp(n,"updateLayoutParams"))goto fail;
 if(!update(o))return jv_none();
 fail:
 jni_throw("java/lang/IllegalArgumentException","Invalid HAL layout state");return jv_none();
}
