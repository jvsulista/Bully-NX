#include "bully_hal_entry.h"
#include "bully_app_info.h"
#include "bully_hal_loop.h"
#include "util.h"
#include <stdint.h>
#include <string.h>
static const char cls[]="com/rockstargames/hal/ActivityWrapper";
typedef struct {const char *method,*sig,*symbol;} Entry;
static const Entry entries[]={
 {"setLanguage","(Ljava/lang/String;Ljava/lang/String;)V","Java_com_rockstargames_hal_ActivityWrapper_setLanguage"},
 {"setVersionNumber","(Ljava/lang/String;)V","Java_com_rockstargames_hal_ActivityWrapper_setVersionNumber"},
 {"setCurrentScreenSize","(II)V","Java_com_rockstargames_hal_ActivityWrapper_setCurrentScreenSize"},
 {"main","()V","Java_com_rockstargames_hal_ActivityWrapper_main"}
};
void *bully_jni_native_sig(const char*,const char*,const char*);
int bully_jni_exception_pending(void);
static uintptr_t checked(so_module *game,unsigned i,int registered){
 uintptr_t a=registered?(uintptr_t)bully_jni_native_sig(cls,entries[i].method,entries[i].sig):0;
 if(!a)a=so_try_find_addr_rx(game,entries[i].symbol);
 if(!a)return 0;
 so_module *owner=so_find_module_by_addr((void*)(a&~1u));
 if(owner!=game||(registered&&owner->state!=SO_SEALED))return 0;
 uintptr_t b=(uintptr_t)owner->load_virtbase;
 uintptr_t p=a&~1u;
 if(p<b)return 0;
 uint64_t off=p-b;
 for(int j=0;j<owner->phnum;j++){
  const Elf32_Phdr *seg=&owner->phdr[j];
  if(seg->p_type==PT_LOAD&&(seg->p_flags&PF_X)&&off>=seg->p_vaddr&&off+2<=(uint64_t)seg->p_vaddr+seg->p_memsz)return a;
 }
 return 0;
}
int bully_hal_preflight(so_module *game){
 if(!game)return -1;
 for(unsigned i=0;i<sizeof entries/sizeof entries[0];i++){
  if(!checked(game,i,0)){debugPrintf("[hal] missing/invalid %s%s\n",entries[i].method,entries[i].sig);return -1;}
 }
 debugPrintf("[hal] all four runMain native exports validated\n");return 0;
}
int bully_hal_run_main(so_module *game,JObj *wrapper,const char *language,const char *country,const char *version,int width,int height){
 if(!game||game->state!=SO_SEALED||!game->inited||!g_jni_env||!wrapper||
    !jni_is(wrapper,cls)||!language||!country||!version||width<=0||height<=0||bully_jni_exception_pending())return -1;
 BullyManifest meta;
 if(bully_read_manifest(&meta)||strcmp(version,meta.version)){
  debugPrintf("[hal] requested version differs from actual local APK metadata\n");return -1;
 }
 uintptr_t a[4];
 for(unsigned i=0;i<4;i++)if(!(a[i]=checked(game,i,1)))return -1;
 JObj *lang=jni_str(language),*region=jni_str(country),*ver=jni_str(meta.version);
 int rc=-1;
 if(!lang||!region||!ver)goto done;
 ((void(*)(void*,JObj*,JObj*,JObj*))a[0])(g_jni_env,wrapper,lang,region);
 if(bully_jni_exception_pending())goto done;
 ((void(*)(void*,JObj*,JObj*))a[1])(g_jni_env,wrapper,ver);
 if(bully_jni_exception_pending())goto done;
 ((void(*)(void*,JObj*,jint,jint))a[2])(g_jni_env,wrapper,width,height);
 if(bully_jni_exception_pending())goto done;
 if(bully_hal_loop_prepare(game,wrapper))goto done;
 debugPrintf("[hal] entering ActivityWrapper.main at %p\n",(void*)a[3]);log_flush_ring();
 ((void(*)(void*,JObj*))a[3])(g_jni_env,wrapper);
 if(bully_jni_exception_pending()){jni_exception_report("ActivityWrapper.main");log_flush_ring();goto done;}
 debugPrintf("[hal] original ActivityWrapper.main returned\n");log_flush_ring();rc=0;
 done:
 jni_release(lang);jni_release(region);jni_release(ver);
 return rc;
}
