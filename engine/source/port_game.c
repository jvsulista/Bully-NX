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
#include "bully_hal_entry.h"
#include "bully_native_boot.h"
#include "bully_activity.h"
#include "rt_boot.h"
#include "error.h"
#include "rt_window.h"
#include "rt_cfg.h"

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
  .libs=libs,.nlibs=COUNT,.libs_p0=600,.libs_p1=760,.classes_p0=760,.classes_p1=850
};
/* Extract the exact APK members into the Android native-library directory,
 * separate from saves and other user files. The loader enumerates it with opendir. */
static void native_path(char *out,size_t cap,const char *name){
 char member[192];
 int n=snprintf(member,sizeof member,"native/%s",name);
 if(n<0||(size_t)n>=sizeof member)fatal_error("Native library name too long");
 rt_root_path(out,cap,member);
}
int port_setup_lib_override(const char *lib,unsigned long crc,RtSetupCtx *ctx){
 unsigned i=0;for(;i<COUNT;i++)if(!strcmp(lib,modules[i].name))break;
 if(i==COUNT||crc!=modules[i].crc)fatal_error("Unknown native library in setup");
 char member[160],path[512];
 snprintf(member,sizeof member,"lib/armeabi-v7a/%s",lib);
 native_path(path,sizeof path,lib);
 if(rt_file_size(path)==(long)modules[i].bytes&&rt_crc_of_file(path)==crc)return 1;
 int idx=mz_zip_reader_locate_file(ctx->apk,member,NULL,MZ_ZIP_FLAG_CASE_SENSITIVE);
 if(idx<0||rt_setup_extract_entry(ctx->apk,idx,path,"Extracting native libraries",600+(int)(i*160/COUNT),600+(int)((i+1)*160/COUNT))||
    rt_file_size(path)!=(long)modules[i].bytes||rt_crc_of_file(path)!=crc)
   fatal_error("Cannot extract verified native library %s",lib);
 return 1;
}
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
typedef struct {const char *label;unsigned index;int last_bar,last_log;} ObbProgress;
static void obb_progress(uint64_t done,uint64_t total,void *opaque){
 ObbProgress *p=opaque;
 int bar=total?(int)(done*300ull/total):0;
 int percent=total?(int)(done*100ull/total):0;
 if(bar!=p->last_bar){
  dcr_setup_progress(p->label,(int)(p->index*300)+bar);
  p->last_bar=bar;
 }
 if(percent==100||percent>=p->last_log+5||p->last_log<0){
  debugPrintf("[bully] OBB %u/2: %d%% (%llu/%llu bytes)\n",p->index+1,percent,(unsigned long long)done,(unsigned long long)total);
  log_flush_ring();p->last_log=percent;
 }
}
static int verify_obbs(void) {
  const struct {const char *name;uint64_t size;uint32_t crc;} obbs[]={
    {"obb/main.11.com.rockstargames.bully.obb",1783419053ull,0xd7dcc82cu},
    {"obb/patch.11.com.rockstargames.bully.obb",1163184843ull,0x577b8fe2u}
  };
  for(unsigned i=0;i<sizeof obbs/sizeof obbs[0];i++){
    char path[512];rt_root_path(path,sizeof path,obbs[i].name);
    debugPrintf("[bully] verifying %s\n",path);
    ObbProgress p={i?"Verificando OBB 2/2 (patch)":"Verificando OBB 1/2 (principal)",i,-1,-1};
    BullyObbResult result={0};
    int rc=bully_obb_verify_progress(path,obbs[i].size,obbs[i].crc,obb_progress,&p,&result);
    if(rc){
      debugPrintf("[bully] OBB verification failed: %d errno=%d read=%llu crc=%08x\n",rc,result.system_error,(unsigned long long)result.bytes,result.crc);
      log_flush_ring();
      fatal_error("Falha ao verificar OBB %u/2 (erro %d, errno %d).\n%s\nConfira nome, tamanho e cartao SD.",i+1,rc,result.system_error,path);
    }
    debugPrintf("[bully] OBB %u/2 OK: %llu bytes CRC %08x\n",i+1,(unsigned long long)result.bytes,result.crc);
    log_flush_ring();
  }
  return 0;
}
int port_load(const char *apk) {
  debugPrintf("[bully] V0.114: validating APK native library inventory\n");log_flush_ring();
  if(verify_apk(apk)) fatal_error("APK incompativel com esta versao do port.");
  if(verify_obbs()) fatal_error("Falha na verificacao dos OBBs.");
  debugPrintf("[bully] both OBBs verified; extracting APK libraries and classes\n");log_flush_ring();
  dcr_setup_progress("Preparando bibliotecas Android",600);
  dcr_setup_from_apk(apk);
  debugPrintf("[bully] APK setup returned; validating native libraries\n");log_flush_ring();
  char paths[COUNT][256];
  uint32_t deps[COUNT]={0},startup_mask=0;
  unsigned order[COUNT];
  int blocked=0;
  for(unsigned i=0;i<COUNT;i++){
    native_path(paths[i],sizeof paths[i],modules[i].name);
    debugPrintf("[bully] validating native library %u/%u: %s\n",i+1,(unsigned)COUNT,modules[i].name);log_flush_ring();
    int rc=verify_local(paths[i],&modules[i],&deps[i]);
    if(rc<0)fatal_error("Falha na validacao da biblioteca %s (%d)",modules[i].name,rc);
    if(rc)blocked=1;
  }
  if(bully_dependency_order(deps,COUNT,2,order,&startup_mask))fatal_error("Dependencias nativas invalidas");
  for(unsigned j=0;j<COUNT;j++){
    unsigned i=order[j];
    debugPrintf("[bully] native staging plan %u: %s (%s)\n",j+1,modules[i].name,(startup_mask&(1u<<i))?"DT_NEEDED startup closure":"outside startup closure");
  }
  if(blocked)fatal_error("Inicializadores nativos incompativeis");
  /* so_load uses section-based symbol metadata. A separate bounds/relocation
   * audit must pass before this phase may run. The build currently keeps
   * this gate closed, even if the import generator eventually passes. */
#if defined(BULLY_ENABLE_RELOCATION_BRINGUP) && BULLY_ENABLE_RELOCATION_BRINGUP
  for(unsigned j=0;j<COUNT;j++){
    unsigned i=order[j];
    debugPrintf("[bully] staging %s\n",modules[i].name);log_flush_ring();
    int rc=so_load(&modules[i].image,paths[i],NULL,64u*1024u*1024u);
    if(rc)fatal_error("Falha ao carregar %s (%d)",modules[i].name,rc);
  }
  for(unsigned i=0;i<COUNT;i++)
    if(so_relocate(&modules[i].image)!=0) return -1;
  for(unsigned i=0;i<COUNT;i++){
    int fixed=so_fix_kuser_helpers(&modules[i].image);
    if(fixed<0)return -1;
    debugPrintf("[bully] %s: %d Linux kernel helper references adapted\n",modules[i].name,fixed);
  }
  int missing=0;
  for(unsigned i=0;i<COUNT;i++)
    missing+=so_resolve(&modules[i].image,dcr_imports,dcr_imports_count,0);
  debugPrintf("[bully] unresolved relocation sites: %d\n",missing);
  if(missing) fatal_error("Funcoes nativas nao resolvidas: %d",missing);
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
  if(!so_try_find_addr_rx(game,"JNI_OnLoad") || bully_hal_preflight(game)) fatal_error("Entradas JNI da engine nao encontradas");
#if defined(BULLY_ENABLE_NATIVE_STARTUP_TEST) && BULLY_ENABLE_NATIVE_STARTUP_TEST
  /* Runtime main now initializes guest scheduler and services before port_run. */
  dcr_setup_progress("Preparando servicos do Switch",950);
  debugPrintf("[bully] validated staging complete; proceeding to runtime services\n");log_flush_ring();
  return 0;
#endif
#endif
  debugPrintf("[bully] guest lifecycle not ready; execution disabled\n");
  return -1;
}
void port_run(void) {
#if defined(BULLY_ENABLE_RELOCATION_BRINGUP) && BULLY_ENABLE_RELOCATION_BRINGUP && defined(BULLY_ENABLE_NATIVE_STARTUP_TEST) && BULLY_ENABLE_NATIVE_STARTUP_TEST
  const RtConfig *cfg=rt_config();
  if(!cfg||cfg->res_w<=0||cfg->res_h<=0)fatal_error("Invalid rendering configuration");
  dcr_window_set_size(cfg->res_w,cfg->res_h);
  int w,h;dcr_window_size(&w,&h);
  if(w!=cfg->res_w||h!=cfg->res_h)fatal_error("Rendering size mismatch");
  debugPrintf("[bully] runtime services ready; virtual display %dx%d\n",w,h);
  so_module *boot[BULLY_MODULE_COUNT];
  for(unsigned i=0;i<COUNT;i++)boot[i]=&modules[i].image;
  dcr_setup_progress("Inicializando engine nativa",970);
  log_flush_ring();
  int rc=bully_native_boot(boot);
  if(rc)fatal_error("Inicializacao nativa falhou (%d). Consulte debug.log.",rc);
  debugPrintf("[bully] original native startup returned; activity/PreLoadGame still required\n");log_flush_ring();
  dcr_setup_progress("Inicializando recursos originais do APK",980);
  rc=bully_activity_assets_start(&modules[2].image);
  if(rc)fatal_error("Inicializacao dos recursos Android falhou (%d). Consulte debug.log.",rc);
  dcr_setup_progress("Recursos APK validados pela engine",990);
  rc=bully_activity_preload(&modules[2].image,&modules[0].image);
  if(rc)fatal_error("Inicializacao da atividade / PreLoadGame falhou (%d). Consulte debug.log.",rc);
  log_flush_ring();
  rc=bully_activity_hal_context();
  if(rc)fatal_error("Preparacao de contexto/preferencias HAL falhou (%d).",rc);
  dcr_setup_progress("Iniciando interface original do jogo",1000);
  log_flush_ring();
  rc=bully_activity_launch_hal(&modules[2].image);
  if(rc)fatal_error("Inicializacao HAL original falhou (%d). Consulte debug.log.",rc);
#else
  debugPrintf("[bully] guest execution not enabled\n");
#endif
}
