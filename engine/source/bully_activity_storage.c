/* The original WarMedia.FileGetArchiveName switch (0 APK, 1 main, 2 patch)
 * returns guest paths to the files already verified by port_load. This is
 * path discovery, not proof of a license or an Android service result. */
#include "bully_activity_storage.h"
#include "bully_archive_paths.h"
#include "dcr_path.h"
#include "util.h"
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <stdint.h>

#define WM "com/wardrumstudios/utils/WarMedia"
static int in_root(const char *p){
 if(!p)return 0;
 const char *root=dcr_game_root();size_t n=strlen(root);
 return n&&strncmp(p,root,n)==0&&(!p[n]||p[n]=='/');
}
static int archive_available(int index){
 const char *guest=bully_archive_guest(index);if(!guest)return 0;
 char real[DCR_PATH_MAX];const char *p=dcr_translate_path(guest,real,sizeof real);
 struct stat st;uint64_t size=bully_archive_expected_size(index);
 if(!in_root(p)||stat(p,&st)||!S_ISREG(st.st_mode)||st.st_size<=0)return 0;
 if(size&&(uint64_t)st.st_size!=size)return 0;
 if(!index&&strcmp(p,dcr_apk_path()))return 0;
 return access(p,R_OK)==0;
}
static int string_field(JObj *o,const char *field,const char *v){
 JObj *s=jni_str(v);if(!s)return -1;
 jni_set_field(o,field,jv_l(s),1);jni_release(s);
 JObj *stored=jni_get_field(o,field).l;
 return stored&&jni_utf(stored)&&!strcmp(jni_utf(stored),v)?0:-1;
}
static int base_available(void){
 char real[DCR_PATH_MAX];const char *p=dcr_translate_path(DCR_ANDROID_EXT_FILES,real,sizeof real);
 struct stat st;
 if(!in_root(p)||stat(p,&st)||!S_ISDIR(st.st_mode))return 0;
 return access(p,R_OK|W_OK)==0;
}
int bully_activity_storage_prepare(JObj *o){
 if(!o||!jni_is(o,WM)||!base_available())return -1;
 static const char *const fields[]={"apkFileName","expansionFileName","patchFileName"};
 for(int i=0;i<3;i++){
  if(!archive_available(i)){debugPrintf("[activity-storage] unavailable archive %d\n",i);log_flush_ring();return -2-i;}
  if(string_field(o,fields[i],bully_archive_guest(i)))return -5;
  debugPrintf("[activity-storage] archive %d: %s\n",i,bully_archive_guest(i));
 }
 /* WarMedia.GetGameBaseDirectory uses externalFilesDir plus trailing slash.
  * External app data remains separate from read-only expansion archives. */
 if(string_field(o,"baseDirectoryRoot","/storage/emulated/0")||
    string_field(o,"baseDirectory",DCR_ANDROID_EXT_FILES "/"))return -6;
 debugPrintf("[activity-storage] actual APK/OBB paths and writable external data directory ready\n");log_flush_ring();
 return 0;
}
jvalue bully_j_archive_name(JObj *o,const jvalue *a,const JMethod *m){
 (void)m;
 if(!o||!jni_is(o,WM)||!a)return jv_l(NULL);
 int i=a[0].i;
 if(!bully_archive_guest(i))return jv_l(jni_str(""));
 if(!archive_available(i)){jni_throw("java/io/FileNotFoundException",bully_archive_guest(i));return jv_l(NULL);}
 static const char *const fields[]={"apkFileName","expansionFileName","patchFileName"};
 JObj *s=jni_get_field(o,fields[i]).l;
 if(!s||!jni_utf(s)||strcmp(jni_utf(s),bully_archive_guest(i))){
  jni_throw("java/lang/IllegalStateException","Archive paths not initialized");return jv_l(NULL);
 }
 debugPrintf("[activity-storage] FileGetArchiveName(%d) -> %s\n",i,jni_utf(s));log_flush_ring();
 return jv_l(jni_retain(s));
}
jvalue bully_j_game_base_dir(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;(void)m;
 if(!o||!jni_is(o,WM)||!base_available()){
  jni_throw("java/io/IOException","External app directory unavailable");return jv_l(NULL);
 }
 return jv_l(jni_str(DCR_ANDROID_EXT_FILES "/"));
}
jvalue bully_j_get_package_name(JObj *o,const jvalue *a,const JMethod *m){
 (void)m;
 /* The original method returns ApplicationInfo.sourceDir for a named
  * installed package. Only this actual local package is represented. */
 if(!o||!jni_is(o,WM)||!a||!a[0].l||strcmp(jni_utf(a[0].l),PORT_PACKAGE))return jv_l(jni_str(""));
 if(!archive_available(0)){jni_throw("java/io/FileNotFoundException","Local APK unavailable");return jv_l(NULL);}
 return jv_l(jni_str(DCR_ANDROID_APK));
}
