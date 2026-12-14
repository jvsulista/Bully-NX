/* Java-side display geometry uses the very same virtual rendering size as
 * the pinned Switch EGL provider. No Android window callbacks or display
 * capabilities are fabricated; this is a single-window compatibility layer. */
#include "bully_display.h"
#include "rt_window.h"
#include <string.h>

static int get_dimensions(int *w,int *h){
 dcr_window_size(w,h);
 if(*w<=0||*h<=0){jni_throw("java/lang/IllegalStateException","Rendering size unavailable");return 0;}
 return 1;
}
jvalue bully_j_window_manager(JObj *o,const jvalue *a,const JMethod *m){
 if(!o||!jni_is(o,"android/content/Context"))return jv_l(NULL);
 if(!strcmp(m->name,"getSystemService")){
  if(!a||!a[0].l||strcmp(jni_utf(a[0].l),"window"))return jv_l(NULL);
 }
 int w,h;if(!get_dimensions(&w,&h))return jv_l(NULL);
 return jv_l(jni_singleton("android/view/WindowManager"));
}
jvalue bully_j_window(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;(void)m;
 if(!o||!jni_is(o,"android/app/Activity"))return jv_l(NULL);
 /* No window is returned merely because an Activity-shaped object exists.
  * The activity setup must first associate a real port window. */
 JObj *window=jni_get_field(o,"bullyWindow").l;
 return jv_l(window?jni_retain(window):NULL);
}
jvalue bully_j_display(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;(void)m;
 if(!o||!jni_is(o,"android/view/WindowManager"))return jv_l(NULL);
 int w,h;if(!get_dimensions(&w,&h))return jv_l(NULL);
 return jv_l(jni_singleton("android/view/Display"));
}
jvalue bully_j_display_dimension(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;if(!o||!jni_is(o,"android/view/Display"))return jv_i(0);
 int w,h;if(!get_dimensions(&w,&h))return jv_i(0);
 return jv_i(!strcmp(m->name,"getHeight")?h:w);
}
jvalue bully_j_display_size(JObj *o,const jvalue *a,const JMethod *m){
 if(!o||!jni_is(o,"android/view/Display"))return jv_none();
 if(!a||!a[0].l){jni_throw("java/lang/NullPointerException","Display output");return jv_none();}
 int w,h;if(!get_dimensions(&w,&h))return jv_none();
 JObj *out=a[0].l;
 if(!strcmp(m->sig,"(Landroid/graphics/Point;)V")){
  if(!jni_is(out,"android/graphics/Point")){jni_throw("java/lang/IllegalArgumentException","Display Point required");return jv_none();}
  jni_set_field(out,"x",jv_i(w),0);jni_set_field(out,"y",jv_i(h),0);
 }else{
  if(!jni_is(out,"android/util/DisplayMetrics")){jni_throw("java/lang/IllegalArgumentException","DisplayMetrics required");return jv_none();}
  jni_set_field(out,"widthPixels",jv_i(w),0);jni_set_field(out,"heightPixels",jv_i(h),0);
  /* This is the compatibility layer's logical coordinate density (mdpi),
   * not a claim about physical panel size or Android device identity. */
  jni_set_field(out,"density",jv_f(1.0f),0);
  jni_set_field(out,"scaledDensity",jv_f(1.0f),0);
  jni_set_field(out,"densityDpi",jv_i(160),0);
 }
 return jv_none();
}
