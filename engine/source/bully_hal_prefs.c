/* andSecureData is a SharedPreferences adapter in the original DEX.
 * Persist real guest writes; never invent purchase, identity or license data.
 * The port file is separate from Android XML; no migration is implied. */
#include "bully_hal_prefs.h"
#include "bully_prefs.h"
#include "dcr_path.h"
#include "util.h"
#include <switch.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
static Mutex lock;
static BpStore committed,staged;
static int ready;
static char path[DCR_PATH_MAX];
int bully_hal_prefs_init(JObj *context){
 if(!context||!jni_is(context,"android/content/Context"))return -1;
 mutexLock(&lock);
 int rc=0;
 if(!ready){
  const char *root=dcr_game_root();
  int n=snprintf(path,sizeof path,"%s/data/shared_prefs/prefs.bnx",root);
  if(n<0||(size_t)n>=sizeof path||bp_load(&committed,path))rc=-1;
  else{staged=committed;ready=1;}
 }
 mutexUnlock(&lock);return rc;
}
static jvalue fail(const char *message){
 jni_throw("java/io/IOException",message);return jv_none();
}
jvalue bully_j_hal_prefs(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;const char *n=m->name;
 if(!strcmp(n,"Init")){
  if(!a||bully_hal_prefs_init(a[0].l))return fail("Preferences unavailable or damaged");
  return jv_none();
 }
 mutexLock(&lock);
 jvalue result=jv_none();const char *error=NULL;
 if(!ready){error="Preferences not initialized";goto done;}
 if(!strcmp(n,"Save")){
  int stage=bp_save(&staged,path);
  if(stage){
   int e=errno;
   debugPrintf("[hal-prefs] commit failed stage=%d errno=%d (%s)\n",stage,e,strerror(e));log_flush_ring();
   error="Unable to commit preferences";
  }else{
   committed=staged;
   debugPrintf("[hal-prefs] actual SD commit complete entries=%u\n",committed.count);log_flush_ring();
  }
  goto done;
 }
 if(!a||!a[0].l||!jni_is(a[0].l,"java/lang/String")){error="Invalid preference key";goto done;}
 const char *key=jni_utf(a[0].l);
 if(strlen(key)>=BP_KEY){error="Preference key too long";goto done;}
 BpKind kind=0;
 if(!strcmp(n+3,"Bool"))kind=BP_BOOL;
 else if(!strcmp(n+3,"Int"))kind=BP_INT;
 else if(!strcmp(n+3,"Float"))kind=BP_FLOAT;
 else if(!strcmp(n+3,"String"))kind=BP_STRING;
 if(!kind){error="Unknown preference method";goto done;}
 if(!strncmp(n,"Get",3)){
  const BpEntry *e=bp_get(&committed,key);
  if(e&&e->kind!=kind){error="Preference type mismatch";goto done;}
  /* Original DEX defaults: false, -1, -1.0f, empty string. */
  if(kind==BP_BOOL)result=jv_z(e?e->bits!=0:0);
  else if(kind==BP_INT){jint i=-1;if(e)memcpy(&i,&e->bits,4);result=jv_i(i);}
  else if(kind==BP_FLOAT){float f=-1.0f;if(e)memcpy(&f,&e->bits,4);result=jv_f(f);}
  else result=jv_l(jni_str(e?e->text:""));
 }else if(!strncmp(n,"Set",3)){
  uint32_t bits=0;const char *str=NULL;
  if(kind==BP_BOOL)bits=a[1].z!=0;
  else if(kind==BP_INT)memcpy(&bits,&a[1].i,4);
  else if(kind==BP_FLOAT)memcpy(&bits,&a[1].f,4);
  else{
   if(!a[1].l||!jni_is(a[1].l,"java/lang/String")){error="Invalid preference string";goto done;}
   str=jni_utf(a[1].l);
  }
  if(bp_put(&staged,key,kind,bits,str))error="Preference storage limit exceeded";
 }else error="Unknown preference operation";
 done:
 mutexUnlock(&lock);
 return error?fail(error):result;
}
