/* Expose the actual local installation paths, not a fabricated Android
 * package signature, purchase status, identity token or entitlement. */
#include "bully_app_info.h"
#include "dcr_path.h"
#include "dcr_setup.h"
#include <sys/stat.h>
#include <string.h>

#define APP_CLASS "android/content/pm/ApplicationInfo"
#define PM_CLASS "android/content/pm/PackageManager"
#define NATIVE_DIR "/data/app/" PORT_PACKAGE "-1/lib/arm"
#define DATA_DIR "/data/data/" PORT_PACKAGE

static int existing_path(const char *guest,int directory){
 char buf[DCR_PATH_MAX];
 const char *p=dcr_translate_path(guest,buf,sizeof buf);
 struct stat st;
 if(!p||!*p||stat(p,&st))return 0;
 return directory?S_ISDIR(st.st_mode):S_ISREG(st.st_mode);
}
static int installed(void){
 const char *apk=dcr_apk_path();
 return apk&&*apk&&existing_path(DCR_ANDROID_APK,0)&&
  existing_path(NATIVE_DIR,1)&&existing_path(DATA_DIR,1);
}
static int string_field(JObj *o,const char *name,const char *val){
 JObj *s=jni_str(val);
 if(!s)return -1;
 jni_set_field(o,name,jv_l(s),1);
 jni_release(s);
 return 0;
}
jvalue bully_j_application_info(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;
 /* PackageManager.getApplicationInfo: only the locally supplied package,
  * and only ordinary metadata (flags zero). Never pretend to supply signing
  * certificates, permissions or other requested metadata. */
 if(!strcmp(m->sig,"(Ljava/lang/String;I)Landroid/content/pm/ApplicationInfo;")){
  if(!a||!a[0].l||strcmp(jni_utf(a[0].l),PORT_PACKAGE)){
   jni_throw("android/content/pm/PackageManager$NameNotFoundException","Package not installed");return jv_l(NULL);
  }
  if(a[1].i!=0){jni_throw("java/lang/UnsupportedOperationException","Package metadata flags not implemented");return jv_l(NULL);}
 }
 if(!installed()){
  jni_throw("java/lang/IllegalStateException","Local APK or application directories unavailable");return jv_l(NULL);
 }
 JObj *info=jni_new(APP_CLASS);
 if(!info)return jv_l(NULL);
 if(string_field(info,"packageName",PORT_PACKAGE)||
    string_field(info,"sourceDir",DCR_ANDROID_APK)||
    string_field(info,"publicSourceDir",DCR_ANDROID_APK)||
    string_field(info,"nativeLibraryDir",NATIVE_DIR)||
    string_field(info,"dataDir",DATA_DIR)){
  jni_release(info);jni_throw("java/lang/OutOfMemoryError","ApplicationInfo");return jv_l(NULL);
 }
 return jv_l(info);
}
jvalue bully_j_package_path(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;(void)a;(void)m;
 if(!existing_path(DCR_ANDROID_APK,0)){
  jni_throw("java/lang/IllegalStateException","Local APK unavailable");return jv_l(NULL);
 }
 return jv_l(jni_str(DCR_ANDROID_APK));
}
jvalue bully_j_package_manager(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;(void)m;
 if(!o||!jni_is(o,"android/content/Context")||!installed())return jv_l(NULL);
 return jv_l(jni_singleton(PM_CLASS));
}
jvalue bully_j_application_context(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;(void)m;
 if(!o||!jni_is(o,"android/content/Context")||!installed())return jv_l(NULL);
 return jv_l(jni_singleton("android/app/Application"));
}

/* Read bounded binary XML from the actual local APK; no version guess. */
int bully_read_manifest(BullyManifest *out){
 const char *apk=dcr_apk_path();
 if(!out||!apk||!*apk)return -1;
 mz_zip_archive zip={0};
 if(!mz_zip_reader_init_file(&zip,apk,0))return -1;
 int idx=mz_zip_reader_locate_file(&zip,"AndroidManifest.xml",NULL,MZ_ZIP_FLAG_CASE_SENSITIVE);
 mz_zip_archive_file_stat st;
 int rc=-1;
 if(idx>=0&&mz_zip_reader_file_stat(&zip,(mz_uint)idx,&st)&&st.m_uncomp_size>=8&&st.m_uncomp_size<=1024u*1024u){
  size_t len=0;void *raw=mz_zip_reader_extract_to_heap(&zip,(mz_uint)idx,&len,0);
  if(raw&&len==st.m_uncomp_size&&!bully_manifest_parse(raw,len,out)&&!strcmp(out->package,PORT_PACKAGE))rc=0;
  if(raw)mz_free(raw);
 }
 mz_zip_reader_end(&zip);
 return rc;
}
jvalue bully_j_package_info(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;(void)m;
 if(!a||!a[0].l||strcmp(jni_utf(a[0].l),PORT_PACKAGE)){
  jni_throw("android/content/pm/PackageManager$NameNotFoundException","Package not installed");return jv_l(NULL);
 }
 if(a[1].i!=0){
  jni_throw("java/lang/UnsupportedOperationException","Requested package flags not implemented");return jv_l(NULL);
 }
 BullyManifest meta;
 if(!installed()||bully_read_manifest(&meta)||meta.code>0x7fffffffu){
  jni_throw("java/lang/IllegalStateException","Local package metadata unavailable");return jv_l(NULL);
 }
 JObj *info=jni_new("android/content/pm/PackageInfo");
 if(!info)return jv_l(NULL);
 if(string_field(info,"packageName",meta.package)||string_field(info,"versionName",meta.version)){
  jni_release(info);jni_throw("java/lang/OutOfMemoryError","PackageInfo");return jv_l(NULL);
 }
 jni_set_field(info,"versionCode",jv_i((jint)meta.code),0);
 return jv_l(info);
}
