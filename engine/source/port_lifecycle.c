/* Required runtime contracts. No fake Java handlers; the lifecycle is not
 * enabled until real methods have been implemented. */
#include "jni.h"
#include "rt_cfg.h"
#include "watchdog.h"
#include "dcr_path.h"
#include "dcr_setup.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>
/* File objects hold Android-side paths; native file I/O translates them
 * through dcr_translate_path. Never invent directory success. */
static void free_path(JObj *o) { free(o->p); }
static jvalue make_dir(const char *path) {
  char buf[DCR_PATH_MAX];
  const char *real=dcr_translate_path(path,buf,sizeof buf);
  struct stat st;
  if(!real) return jv_l(NULL);
  rt_mkdirs(real);
  if(stat(real,&st)!=0 || !S_ISDIR(st.st_mode)) {
    jni_throw("java/io/IOException","Unable to create app storage directory");
    return jv_l(NULL);
  }
  JObj *o=jni_new("java/io/File");
  if(!o) return jv_l(NULL);
  size_t n=strlen(path)+1;
  o->p=malloc(n);
  if(!o->p){jni_release(o);return jv_l(NULL);}
  memcpy(o->p,path,n); o->finalize=free_path;
  return jv_l(o);
}
static jvalue files_dir(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)a;(void)m;return make_dir(DCR_ANDROID_FILES);
}
static jvalue cache_dir(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)a;(void)m;return make_dir(DCR_ANDROID_CACHE);
}
static jvalue external_dir(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)m;
  const char *type=a&&a[0].l?jni_utf(a[0].l):"";
  if(!*type) return make_dir(DCR_ANDROID_EXT_FILES);
  if(strchr(type,'/')||strchr(type,'\\')||!strcmp(type,".")||!strcmp(type,"..")) return jv_l(NULL);
  char path[512];
  int n=snprintf(path,sizeof path,"%s/%s",DCR_ANDROID_EXT_FILES,type);
  return n<0||(size_t)n>=sizeof path?jv_l(NULL):make_dir(path);
}
static jvalue obb_dir(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)a;(void)m;
  return make_dir("/storage/emulated/0/Android/obb/" PORT_PACKAGE);
}
static jvalue file_path(JObj *o,const jvalue *a,const JMethod *m) {
  (void)a;(void)m;
  if(!o||!o->p) {jni_throw("java/lang/IllegalStateException","Uninitialized File");return jv_l(NULL);}
  return jv_l(jni_str((const char*)o->p));
}
static jvalue assets(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)a;(void)m;
  const char *apk=dcr_apk_path();
  return apk&&*apk?jv_l(jni_singleton("android/content/res/AssetManager")):jv_l(NULL);
}
static jvalue package_name(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)a;(void)m;
  return jv_l(jni_str(PORT_PACKAGE));
}
const JMethodDef jni_method_defs[]={
  {"android/content/Context","getAssets","()Landroid/content/res/AssetManager;",assets},
  {"android/content/Context","getPackageName","()Ljava/lang/String;",package_name},
  {"android/content/Context","getFilesDir","()Ljava/io/File;",files_dir},
  {"android/content/Context","getObbDir","()Ljava/io/File;",obb_dir},
  {"android/content/Context","getCacheDir","()Ljava/io/File;",cache_dir},
  {"android/content/Context","getExternalFilesDir","(Ljava/lang/String;)Ljava/io/File;",external_dir},
  {"java/io/File","getAbsolutePath","()Ljava/lang/String;",file_path},
  {"java/io/File","getPath","()Ljava/lang/String;",file_path},
  {0}
};
const JFieldDef jni_field_defs[]={{0}};
const char *const jni_class_supers[][2]={
  {"com/rockstargames/bully/bully","com/rockstargames/bully/bully_base"},
  {"com/rockstargames/bully/bully_base","com/wardrumstudios/WarEngine"},
  {"com/wardrumstudios/WarEngine","com/wardrumstudios/utils/WarMedia"},
  {"com/wardrumstudios/utils/WarMedia","com/wardrumstudios/utils/WarGamepad"},
  {"com/wardrumstudios/utils/WarGamepad","com/wardrumstudios/utils/WarBilling"},
  {"com/wardrumstudios/utils/WarBilling","com/wardrumstudios/utils/WarBase"},
  {"com/wardrumstudios/utils/WarBase","com/nvidia/devtech/NvEventQueueActivity"},
  {"com/nvidia/devtech/NvEventQueueActivity","android/app/Activity"},
  {"android/app/Activity","android/view/ContextThemeWrapper"},
  {"android/view/ContextThemeWrapper","android/content/ContextWrapper"},
  {"android/content/ContextWrapper","android/content/Context"},
  {0}
};
const char *const jni_missing_classes[]={0};
void dcr_config_load(void) {
  static const CfgOpt opts[]={
    CFG_ROW_RESOLUTION("720",CFG_HELP_RESOLUTION),
    {"performance","boost_cpu_when_loading","false","Keep stock CPU clocks.",CFG_BOOL,NULL,NULL,0,0,0,0},
    CFG_ROW_LOG_JNI(CFG_HELP_LOG_JNI,NULL)
  };
  static const CfgTable table={.opts=opts,.nopts=CFG_COUNT(opts),.version=1};
  rt_config_load(&table);
}
uint64_t dcr_boot_frames(void) {return 0;}
