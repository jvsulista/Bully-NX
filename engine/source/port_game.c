/* Production engine bring-up. Never execute guest code until all gates pass. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "dcr_setup.h"
#include "so_util.h"
#include "imports.h"
#include "util.h"
#include "bully_stage.h"
#include "bully_elf_guard.h"
#include "bully_obb.h"
#include "bully_init_guard.h"
#include "bully_dependencies.h"
#include "bully_wrapper.h"
#include "rt_boot.h"

typedef struct {
  const char *name;
  unsigned long bytes,crc;
  so_module image;
} BullyModule;
/* Exact native members of the supplied ARM32 APK. Order places directly
 * needed guest libraries first. Constructor ordering is NOT established yet. */
static BullyModule modules[]={
  {"libFastman92pluginLoader_ANDROID_ARM32.so",128616ul,0x4fad6c52ul,{0}},
  {"libImmEmulatorJ.so",1307640ul,0x2b189d44ul,{0}},
  {"libBully.so",14287252ul,0x443be80bul,{0}},
  {"libplugin_fastman92limitAdjuster_ANDROID_ARM32.so",842060ul,0x6172a3aful,{0}},
  {"libcleo.so",83232ul,0xf8e8e8e7ul,{0}}
};
#define COUNT (sizeof modules/sizeof modules[0])
static const char *const libs[]={
  "libFastman92pluginLoader_ANDROID_ARM32.so","libImmEmulatorJ.so","libBully.so",
  "libplugin_fastman92limitAdjuster_ANDROID_ARM32.so","libcleo.so"
};
const RtSetupPlan port_setup_plan={
  .libs=libs,.nlibs=COUNT,.libs_p0=0,.libs_p1=850,.classes_p0=850,.classes_p1=1000
};
static int verify_apk(const char *apk) {
  mz_zip_archive zip={0};
  if(!mz_zip_reader_init_file(&zip,apk,0)) return -1;
  int rc=0;
  for(unsigned i=0;i<COUNT;i++){
    char member[160];
    snprintf(member,sizeof member,"lib/armeabi-v7a/%s",modules[i].name);
    int idx=mz_zip_reader_locate_file(&zip,member,NULL,MZ_ZIP_FLAG_CASE_SENSITIVE);
    mz_zip_archive_file_stat st;
    if(idx<0 || !mz_zip_reader_file_stat(&zip,(mz_uint)idx,&st) ||
       st.m_uncomp_size!=modules[i].bytes || st.m_crc32!=modules[i].crc) {
      debugPrintf("[bully] unsupported module version: %s\n",modules[i].name);
      rc=-1;break;
    }
  }
  mz_zip_reader_end(&zip);
  return rc;
}
static int verify_local(const char *path,const BullyModule *m,uint32_t *deps) {
  if(rt_file_size(path)!=(long)m->bytes || rt_crc_of_file(path)!=m->crc) return -1;
  size_t n=0, span=0;
  unsigned loads=0;
  uint8_t *bytes=rt_read_whole(path,&n);
  int rc=bytes?bully_stage_verify(bytes,n,&span,&loads):-1;
  unsigned relocs=0;
  if(!rc) rc=bully_elf_guard(bytes,n,&relocs);
  if(!rc) rc=bully_read_dependencies(bytes,n,libs,COUNT,deps);
  BullyInitInfo init={0};
  if(!rc){
    rc=bully_init_guard(bytes,n,&init);
    debugPrintf("[bully] %s: dynamic constructors=%u; section constructors=%u; check=%d\n",m->name,init.dynamic_count,init.section_count,rc);
    if(rc==1 && !strcmp(m->name,"libBully.so") && !bully_wrapper_verify(bytes,n,init.dynamic_address,init.dynamic_count,init.section_address,init.section_count)) {
      debugPrintf("[bully] verified JNI_OnLoad delegated constructor table; never run .init_array separately\n");
      rc=0;
    } else if(rc==1) debugPrintf("[bully] refusing unknown constructor discrepancy\n");
  }
  free(bytes);
  if(rc) return rc;
  debugPrintf("[bully] %s: %u segments, %lu bytes, %u validated relocation records\n",m->name,loads,(unsigned long)span,relocs);
  return 0;
}
static int verify_obbs(void) {
  const struct {const char *name;uint64_t size;uint32_t crc;} obbs[]={
    {"obb/main.11.com.rockstargames.bully.obb",1783419053ull,0xd7dcc82cu},
    {"obb/patch.11.com.rockstargames.bully.obb",1163184843ull,0x577b8fe2u}
  };
  for(unsigned i=0;i<sizeof obbs/sizeof obbs[0];i++){
    char path[512];rt_root_path(path,sizeof path,obbs[i].name);
    debugPrintf("[bully] verifying %s\n",path);
    int rc=bully_obb_verify_file(path,obbs[i].size,obbs[i].crc);
    if(rc){debugPrintf("[bully] OBB verification failed: %d\n",rc);return rc;}
  }
  return 0;
}
int port_load(const char *apk) {
  if(verify_apk(apk)) return -1;
  if(verify_obbs()) return -1;
  dcr_setup_from_apk(apk);
  char paths[COUNT][256];
  uint32_t deps[COUNT]={0},startup_mask=0;
  unsigned order[COUNT];
  int blocked=0;
  for(unsigned i=0;i<COUNT;i++){
    rt_root_path(paths[i],sizeof paths[i],modules[i].name);
    int rc=verify_local(paths[i],&modules[i],&deps[i]);
    if(rc<0){debugPrintf("[bully] module failed structural validation: %s (%d)\n",modules[i].name,rc);return -1;}
    if(rc)blocked=1;
  }
  if(bully_dependency_order(deps,COUNT,2,order,&startup_mask))return -1;
  for(unsigned j=0;j<COUNT;j++){
    unsigned i=order[j];
    debugPrintf("[bully] native staging plan %u: %s (%s)\n",j+1,modules[i].name,(startup_mask&(1u<<i))?"DT_NEEDED startup closure":"outside startup closure");
  }
  if(blocked)return -1;
  /* so_load uses section-based symbol metadata. A separate bounds/relocation
   * audit must pass before this phase may run. The build currently keeps
   * this gate closed, even if the import generator eventually passes. */
#if defined(BULLY_ENABLE_RELOCATION_BRINGUP) && BULLY_ENABLE_RELOCATION_BRINGUP
  for(unsigned j=0;j<COUNT;j++){
    unsigned i=order[j];
    if(so_load(&modules[i].image,paths[i],NULL,64u*1024u*1024u)!=0)return -1;
  }
  for(unsigned i=0;i<COUNT;i++)
    if(so_relocate(&modules[i].image)!=0) return -1;
  int missing=0;
  for(unsigned i=0;i<COUNT;i++)
    missing+=so_resolve(&modules[i].image,dcr_imports,dcr_imports_count,0);
  debugPrintf("[bully] unresolved relocation sites: %d\n",missing);
  if(missing) return -1;
  so_module *game=&modules[2].image;
  /* Existing JNI_OnLoad owns the array. Do not use section-based initialization for libBully.so. */
  game->init_on_dlopen=0;
  /* Validate the relocated table in the staging buffer, before executable mapping. */
  if(game->load_size<0xb203ccu+558u*4u)return -1;
  const uint32_t *init=(const uint32_t*)((const unsigned char*)game->load_base+0xb203ccu);
  uintptr_t bias=(uintptr_t)game->load_virtbase;
  for(unsigned i=0;i<558;i++){
    uint32_t target=init[i];
    if(!target||target==UINT32_MAX)continue;
    uintptr_t addr=(uintptr_t)(target&~1u);
    if(addr<bias)return -1;
    uintptr_t off=addr-bias;
    int executable=0;
    for(int j=0;j<game->phnum;j++){
      const Elf32_Phdr *p=&game->phdr[j];
      if(p->p_type==PT_LOAD&&(p->p_flags&PF_X)&&off>=p->p_vaddr&&(uint64_t)off+2<=(uint64_t)p->p_vaddr+p->p_memsz)executable=1;
    }
    if(!executable)return -1;
  }
  debugPrintf("[bully] relocated delegated constructor targets validated\n");
  /* Guest code remains disabled until real plugin memory patch handling and JNI lifecycle are available. */
  if(!so_try_find_addr_rx(game,"JNI_OnLoad") ||
     !so_try_find_addr_rx(game,"Java_com_rockstargames_hal_ActivityWrapper_main")) return -1;
#endif
  debugPrintf("[bully] guest lifecycle not ready; execution disabled\n");
  return -1;
}
void port_run(void) {
  /* Not reachable until constructor order, lifecycle and services are validated. */
  debugPrintf("[bully] guest execution not enabled\n");
}
