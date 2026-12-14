#include "bully_activity.h"
#include "bully_activity_gl.h"
#include "bully_activity_storage.h"
#include "bully_assets.h"
#include "jni.h"
#include "dcr_path.h"
#include "rt_window.h"
#include "dcr_setup.h"
#include "util.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static JObj *g_activity;
int bully_jni_exception_pending(void);
void *bully_jni_native_sig(const char*,const char*,const char*);

static uintptr_t checked(so_module *game,const char *name){
 uintptr_t a=so_try_find_addr_rx(game,name);
 if(!a||game->state!=SO_SEALED||so_find_module_by_addr((void*)(a&~1u))!=game)return 0;
 uintptr_t base=(uintptr_t)game->load_virtbase,p=a&~1u;
 if(p<base)return 0;
 uint64_t off=p-base;
 for(int i=0;i<game->phnum;i++){
  const Elf32_Phdr *s=&game->phdr[i];
  if(s->p_type==PT_LOAD&&(s->p_flags&PF_X)&&off>=s->p_vaddr&&off+2<=(uint64_t)s->p_vaddr+s->p_memsz)return a;
 }
 return 0;
}
static int compare_native_asset(so_module *game,const char *name){
 uintptr_t op=checked(game,"_Z9NvAPKOpenPKc"),sz=checked(game,"_Z9NvAPKSizePv");
 uintptr_t rd=checked(game,"_Z9NvAPKReadPvjjS_"),cl=checked(game,"_Z10NvAPKClosePv");
 if(!op||!sz||!rd||!cl)return -1;
 void *expected=bully_asset_open_apk(dcr_apk_path(),name,2);
 if(!expected)return -2;
 int32_t n=b_AAsset_getLength(expected);
 int rc=-3;
 unsigned char *a=NULL,*b=NULL;
 void *native=NULL;
 if(n<=0||n>1024*1024)goto done;
 a=malloc((size_t)n);b=malloc((size_t)n);
 if(!a||!b||b_AAsset_read(expected,a,(size_t)n)!=n)goto done;
 native=((void*(*)(const char*))op)(name);
 if(!native)goto done;
 if(((int32_t(*)(void*))sz)(native)!=n)goto done;
 if(((unsigned(*)(void*,unsigned,unsigned,void*))rd)(b,1,(unsigned)n,native)!=(unsigned)n)goto done;
 if(memcmp(a,b,(size_t)n)||bully_jni_exception_pending())goto done;
 debugPrintf("[activity] original NvAPKOpen/Size/Read verified %s: %d bytes\n",name,n);
 log_flush_ring();rc=0;
 done:
 if(native)((void(*)(void*))cl)(native);
 b_AAsset_close(expected);free(a);free(b);return rc;
}
int bully_activity_assets_start(so_module *game){
 if(!game||!game->inited||game->state!=SO_SEALED||!g_jni_env||g_activity||bully_jni_exception_pending())return -1;
 uintptr_t entry=checked(game,"Java_com_nvidia_devtech_NvEventQueueActivity_jniNvAPKInit");
 if(!entry)return -2;
 int w,h;dcr_window_size(&w,&h);
 if(w<=0||h<=0)return -3;
 /* The original onCreate invokes this exact native method with assetMgr
  * obtained from getAssets(). Create the corresponding Java objects first.
  * Window object is a logical host-window association, not a surface callback. */
 JObj *act=jni_new("com/rockstargames/bully/bully");
 JObj *window=jni_new("android/view/Window");
 if(!act||!window){jni_release(act);jni_release(window);return -4;}
 jni_set_field(act,"bullyWindow",jv_l(window),1);
 jni_release(window);
 JMethod *get=jni_method(jni_class("com/rockstargames/bully/bully"),"getAssets","()Landroid/content/res/AssetManager;",0);
 if(!get){jni_release(act);return -5;}
 JObj *manager=jni_call(act,get,NULL).l;
 if(!manager||!jni_is(manager,"android/content/res/AssetManager")||bully_jni_exception_pending()){
  jni_release(manager);jni_release(act);return -5;
 }
 jni_set_field(act,"assetMgr",jv_l(manager),1);
 /* Verify the actual data before handing the manager to the guest. */
 void *idx=bully_asset_open_apk(dcr_apk_path(),"assetfile.txt",2);
 if(!idx){jni_release(manager);jni_release(act);return -6;}
 int32_t count=b_AAsset_getLength(idx);b_AAsset_close(idx);
 if(count<=0||count>1024*1024){jni_release(manager);jni_release(act);return -6;}
 if(bully_activity_storage_prepare(act)){jni_release(manager);jni_release(act);return -11;}
 g_activity=act;
 debugPrintf("[activity] calling original jniNvAPKInit; assetfile.txt %d bytes; display %dx%d\n",count,w,h);log_flush_ring();
 ((void(*)(void*,JObj*,JObj*))entry)(g_jni_env,act,manager);
 jni_release(manager);
 if(bully_jni_exception_pending()){jni_exception_report("jniNvAPKInit");return -7;}
 debugPrintf("[activity] original jniNvAPKInit returned\n");log_flush_ring();
 if(compare_native_asset(game,"assetfile.txt"))return -8;
 if(compare_native_asset(game,"xml/app_data.xml"))return -9;
 debugPrintf("[activity] APK asset bridge verified through original game functions\n");log_flush_ring();
 if(bully_activity_prepare_view(g_activity))return -10;
 debugPrintf("[activity] prepared deferred game view and holder\n");log_flush_ring();
 /* Inspect the next original systemInit native registration. Do not call a
  * guessed address or fake the remaining onCreate/services/preload results. */
 void *next=bully_jni_native_sig("com/nvidia/devtech/NvEventQueueActivity","init","(Z)Z");
 debugPrintf("[activity] registered NvEventQueueActivity.init(Z)Z = %p\n",next);log_flush_ring();
 return 0;
}
