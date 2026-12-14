/* NvUtil is an activity plus a local HashMap, not a licensing service.
 * Populate only the storage values set by the original WarMedia.onCreate. */
#include "bully_nvutil.h"
#include "dcr_path.h"
#include "util.h"
#include <string.h>
#include <switch.h>
#define NV "com/nvidia/devtech/NvUtil"
static Mutex lock;
static JObj *instance;
static struct {JObj *key,*value;} entries[64];
static unsigned count;
static int put(JObj *key,JObj *value){
 if(!key||!jni_is(key,"java/lang/String")||(value&&!jni_is(value,"java/lang/String")))return -1;
 const char *k=jni_utf(key);
 for(unsigned i=0;i<count;i++)if(!strcmp(jni_utf(entries[i].key),k)){
  JObj *v=jni_retain(value);jni_release(entries[i].value);entries[i].value=v;return 0;
 }
 if(count==64)return -1;
 entries[count].key=jni_retain(key);entries[count++].value=jni_retain(value);return 0;
}
int bully_nvutil_prepare(JObj *a){
 if(!a||!jni_is(a,"android/app/Activity"))return -1;
 JObj *root=jni_get_field(a,"baseDirectory").l,*base=jni_get_field(a,"baseDirectoryRoot").l;
 if(!root||!base||strcmp(jni_utf(root),DCR_ANDROID_EXT_FILES "/")||
    strcmp(jni_utf(base),"/storage/emulated/0"))return -1;
 JObj *k1=jni_str("STORAGE_ROOT"),*k2=jni_str("STORAGE_ROOT_BASE");
 if(!k1||!k2){jni_release(k1);jni_release(k2);return -1;}
 mutexLock(&lock);
 if(!instance)instance=jni_singleton(NV);
 int rc=!instance||put(k1,root)||put(k2,base);
 if(!rc)jni_set_field(instance,"activity",jv_l(a),1);
 mutexUnlock(&lock);jni_release(k1);jni_release(k2);
 if(!rc){debugPrintf("[nvutil] STORAGE_ROOT=%s STORAGE_ROOT_BASE=%s\n",jni_utf(root),jni_utf(base));log_flush_ring();}
 return rc?-1:0;
}
jvalue bully_j_nvutil(JObj *o,const jvalue *a,const JMethod *m){
 const char *n=m->name;
 mutexLock(&lock);
 if(!strcmp(n,"getInstance")){
  if(!instance)instance=jni_singleton(NV);
  JObj *r=jni_retain(instance);mutexUnlock(&lock);return jv_l(r);
 }
 jvalue r=jv_none();int bad=0;
 if(!instance||o!=instance||!a)bad=1;
 else if(!strcmp(n,"setActivity")){
  if(!a[0].l||!jni_is(a[0].l,"android/app/Activity"))bad=1;
  else jni_set_field(instance,"activity",a[0],1);
 }else if(!strcmp(n,"setAppLocalValue"))bad=put(a[0].l,a[1].l)!=0;
 else if(!strcmp(n,"getParameter")){
  /* No Android Intent extras were supplied by the Switch loader. */
  r=jv_l(NULL);
 }else if(a[0].l&&jni_is(a[0].l,"java/lang/String")){
  const char *key=jni_utf(a[0].l);int i=-1;
  for(unsigned j=0;j<count;j++)if(!strcmp(jni_utf(entries[j].key),key)){i=(int)j;break;}
  if(!strcmp(n,"hasAppLocalValue"))r=jv_z(i>=0);
  else if(!strcmp(n,"getAppLocalValue"))r=jv_l(i>=0?jni_retain(entries[i].value):NULL);
  else bad=1;
 }else bad=1;
 mutexUnlock(&lock);
 if(bad)jni_throw("java/lang/IllegalArgumentException","Invalid NvUtil call");
 return r;
}
