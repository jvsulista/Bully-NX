/* Implement the activity/context/version subphase of ActivityWrapper.
 * The original setActivity also builds ContainerLayout and TextureAtlasCache.
 * Do not mark those complete here or start main before they are ready. */
#include "bully_hal_context.h"
#include "bully_hal_prefs.h"
#include "bully_hal_atlas.h"
#include "bully_hal_layout.h"
#include "bully_app_info.h"
#include "rt_window.h"
#include "util.h"
#include <string.h>
#include <switch.h>
#define HAL "com/rockstargames/hal/ActivityWrapper"
static JObj *activity,*context,*atlas,*layout;
static int window_width,window_height;
static int transitioning;
int bully_jni_exception_pending(void);
int bully_hal_context_prepare(JObj *a){
 if(activity||!a||!jni_is(a,"android/app/Activity"))return -1;
 JMethod *get=jni_method(jni_class("android/app/Activity"),"getApplicationContext","()Landroid/content/Context;",0);
 JObj *c=jni_call(a,get,NULL).l;
 if(!c||!jni_is(c,"android/content/Context")){jni_release(c);return -2;}
 JObj *root=bully_hal_layout_new(a);
 if(!root){jni_release(c);return -5;}
 jni_set_field(a,"bullyRootLayout",jv_l(root),1);
 JMethod *set=jni_method(jni_class("android/app/Activity"),"setContentView","(Landroid/view/View;)V",0);
 jvalue arg[]={jv_l(root)};
 if(!set){jni_release(root);jni_release(c);return -6;}
 jni_call(a,set,arg);
 if(bully_jni_exception_pending()||jni_get_field(a,"bullyContentView").l!=root){jni_release(root);jni_release(c);return -7;}
 if(bully_hal_prefs_init(a)){jni_release(root);jni_release(c);return -3;}
 atlas=bully_atlas_cache_new();
 if(!atlas){jni_release(root);jni_release(c);return -4;}
 layout=root;
 dcr_window_size(&window_width,&window_height);
 activity=jni_retain(a);context=c;
 debugPrintf("[hal-context] actual activity and application context available; local prefs loaded\n");
 log_flush_ring();return 0;
}
jvalue bully_j_hal_context(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;(void)a;const char *n=m->name;
 if(!strcmp(n,"getInstance"))return jv_l(jni_singleton(HAL));
 if(!activity||!context){jni_throw("java/lang/IllegalStateException","HAL activity context unavailable");return jv_none();}
 if(!strcmp(n,"getTotalMemoryBytes")){
  u64 total=0,used=0;
  if(R_FAILED(svcGetInfo(&total,InfoType_TotalMemorySize,CUR_PROCESS_HANDLE,0))||
     R_FAILED(svcGetInfo(&used,InfoType_UsedMemorySize,CUR_PROCESS_HANDLE,0))||total<=used){
   jni_throw("java/lang/IllegalStateException","Process memory budget unavailable");return jv_j(0);
  }
  u64 budget=(total-used)/4;
  if(budget>256ull*1024*1024)budget=256ull*1024*1024;
  debugPrintf("[hal-context] local heap budget=%llu bytes (process free=%llu)\n",(unsigned long long)budget,(unsigned long long)(total-used));log_flush_ring();
  return jv_j((jlong)budget);
 }
 if(!strcmp(n,"getTransitioning"))return jv_z(transitioning!=0);
 if(!strcmp(n,"setTransitioning")){
  if(!a){jni_throw("java/lang/IllegalArgumentException","Missing transition state");return jv_none();}
  transitioning=a[0].z!=0;return jv_none();
 }
 if(!strcmp(n,"getWindowWidth"))return jv_i(window_width);
 if(!strcmp(n,"getWindowHeight"))return jv_i(window_height);
 if(!strcmp(n,"getScale"))return jv_f(1.0f);
 if(!strcmp(n,"getLayout"))return jv_l(jni_retain(layout));
 if(!strcmp(n,"getTextureAtlasCache"))return jv_l(jni_retain(atlas));
 if(!strcmp(n,"getActivity"))return jv_l(jni_retain(activity));
 if(!strcmp(n,"getApplicationContext"))return jv_l(jni_retain(context));
 if(!strcmp(n,"getVersion")){
  BullyManifest meta;if(bully_read_manifest(&meta)){jni_throw("java/io/IOException","APK version unavailable");return jv_l(NULL);}
  return jv_l(jni_str(meta.version));
 }
 return jv_none();
}
