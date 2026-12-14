#include "bully_native_boot.h"
#include "jni.h"
#include "util.h"
#include <stdint.h>
#include <string.h>

int bully_jni_exception_pending(void);

static int executable(so_module *m,uintptr_t addr){
 if(!m||!addr)return 0;
 uintptr_t base=(uintptr_t)m->load_virtbase, target=addr&~(uintptr_t)1;
 if(target<base)return 0;
 uint64_t off=target-base;
 for(int j=0;j<m->phnum;j++){
  const Elf32_Phdr *p=&m->phdr[j];
  if(p->p_type==PT_LOAD&&(p->p_flags&PF_X)&&off>=p->p_vaddr&&off+2<=(uint64_t)p->p_vaddr+p->p_memsz)return 1;
 }
 return 0;
}
static int table_check(so_module *m){
 if(!m||m->state!=SO_STAGED||!m->so_base||!m->load_base)return -1;
 unsigned tables=0;
 for(unsigned i=0;i<m->elf_hdr->e_shnum;i++){
  const Elf32_Shdr *s=&m->sec_hdr[i];
  if(strcmp(m->shstrtab+s->sh_name,".init_array"))continue;
  if(++tables!=1||s->sh_size%4||(uint64_t)s->sh_addr+s->sh_size>m->load_size)return -1;
  const unsigned char *ptr=(const unsigned char*)m->load_base+s->sh_addr;
  for(unsigned j=0;j<s->sh_size/4;j++){
   uint32_t a;memcpy(&a,ptr+4*j,4);
   if(!a||a==UINT32_MAX)continue;
   so_module *owner=so_find_module_by_addr((void*)(uintptr_t)(a&~1u));
   if(!executable(owner,a))return -1;
  }
 }
 return tables==1?0:-1;
}
static int init_vm(void *ctx){(void)ctx;jni_init();return !g_jni_vm||!g_jni_env||bully_jni_exception_pending();}
static int map_module(void *ctx,unsigned i,int defer){
 so_module *m=((so_module**)ctx)[i];
 debugPrintf("[native-boot] map %s; defer=%d\n",m->base_name,defer);
 m->init_on_dlopen=defer;
 so_finalize(m);
 return m->state!=SO_SEALED;
}
static int constructors(void *ctx,unsigned i){
 so_module *m=((so_module**)ctx)[i];
 if(i==BULLY_GAME||m->state!=SO_SEALED||m->inited)return -1;
 debugPrintf("[native-boot] constructors %s\n",m->base_name);
 so_execute_init_array(m);
 return !m->inited||bully_jni_exception_pending();
}
static int original_onload(void *ctx,unsigned i){
 so_module *m=((so_module**)ctx)[i];
 uintptr_t f=so_try_find_addr_rx(m,"JNI_OnLoad");
 if(m->state!=SO_SEALED||!executable(m,f)||bully_jni_exception_pending())return -1;
 if(i==BULLY_GAME&&m->inited)return -1;
 debugPrintf("[native-boot] original JNI_OnLoad %s\n",m->base_name);
 jint version=((jint(*)(void*,void*))f)(g_jni_vm,NULL);
 debugPrintf("[native-boot] %s JNI version 0x%x\n",m->base_name,(unsigned)version);
 if(!bully_jni_version_supported(version)||bully_jni_exception_pending())return -1;
 /* Only mark the delegated table complete after the original wrapper returns
  * a supported JNI version. No forced success, no duplicate execution. */
 if(i==BULLY_GAME)m->inited=1;
 return 0;
}
int bully_native_boot(so_module *modules[BULLY_MODULE_COUNT]){
 static const char *names[BULLY_MODULE_COUNT]={"libFastman92pluginLoader_ANDROID_ARM32.so","libImmEmulatorJ.so","libBully.so","libplugin_fastman92limitAdjuster_ANDROID_ARM32.so","libcleo.so"};
 if(!modules)return -1;
 for(unsigned i=0;i<BULLY_MODULE_COUNT;i++){
  so_module *m=modules[i];
  if(!m||!m->base_name||strcmp(m->base_name,names[i])||table_check(m))return -1;
 }
 for(unsigned i=0;i<BULLY_MODULE_COUNT;i++)
  if((i==BULLY_IMM||i==BULLY_GAME)&&!executable(modules[i],so_try_find_addr_rx(modules[i],"JNI_OnLoad")))return -1;
 const BullyBootOps ops={init_vm,map_module,constructors,original_onload};
 int rc=bully_boot_sequence(&ops,modules);
 debugPrintf("[native-boot] result=%d\n",rc);
 /* Keep original ELF section metadata for deferred dlopen constructors.
  * Do not claim Java activity setup or app authorization has completed. */
 return rc;
}
