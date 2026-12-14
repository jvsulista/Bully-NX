/* The original andHttp.onPostExecute(null) calls onError(id,-1) and
 * removes the pending connection. We currently lack a compatible HTTP/TLS
 * transport. Report that real limitation asynchronously, never fabricate an
 * HTTP status/body, a login, an entitlement, or a successful connection.
 * Replace this adapter with actual transport once available. */
#include "bully_hal_http.h"
#include "util.h"
#include <switch.h>
#include <stdint.h>
#include <string.h>
#define HTTP "com/rockstargames/hal/andHttp"
#define MAX_PENDING 64
static Mutex lock;
static uintptr_t on_error;
static jint ids[MAX_PENDING];
static unsigned count;
static JObj *owner;
int bully_jni_exception_pending(void);
int bully_hal_http_prepare(so_module *game){
 if(!game||game->state!=SO_SEALED||!game->inited||on_error)return -1;
 uintptr_t a=so_try_find_addr_rx(game,"Java_com_rockstargames_hal_andHttp_onError");
 uintptr_t p=a&~(uintptr_t)1,b=(uintptr_t)game->load_virtbase;
 if(!a||a!=b+0x3457ddu||p<b||so_find_module_by_addr((void*)p)!=game)return -2;
 uint64_t off=p-b;int executable=0;
 for(int i=0;i<game->phnum;i++){
  const Elf32_Phdr *s=&game->phdr[i];
  if(s->p_type==PT_LOAD&&(s->p_flags&PF_X)&&off>=s->p_vaddr&&off+2<=(uint64_t)s->p_vaddr+s->p_memsz)executable=1;
 }
 if(!executable)return -2;
 owner=jni_new(HTTP);if(!owner)return -3;
 on_error=a;return 0;
}
jvalue bully_j_hal_http(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;
 if(!on_error||!a){jni_throw("java/lang/IllegalStateException","HTTP adapter unavailable");return jv_none();}
 jint id=a[0].i;
 mutexLock(&lock);
 unsigned i=0;while(i<count&&ids[i]!=id)i++;
 if(!strcmp(m->name,"cancelConnection")){
  if(i<count){memmove(ids+i,ids+i+1,(count-i-1)*sizeof ids[0]);count--;}
  mutexUnlock(&lock);return jv_none();
 }
 if(i<count||count==MAX_PENDING){
  mutexUnlock(&lock);jni_throw("java/lang/IllegalStateException","Duplicate or excessive HTTP requests");return jv_none();
 }
 ids[count++]=id;mutexUnlock(&lock);
 /* Do not log URL, request headers, credentials or payload. */
 debugPrintf("[hal-http] %s request %d: compatible transport not implemented\n",m->name,id);log_flush_ring();
 return jv_none();
}
int bully_hal_http_poll(void){
 if(!on_error||!owner)return -1;
 /* Bound dispatch to avoid a recursive or infinite request loop. */
 for(int n=0;n<4;n++){
  mutexLock(&lock);
  if(!count){mutexUnlock(&lock);break;}
  jint id=ids[0];memmove(ids,ids+1,(--count)*sizeof ids[0]);mutexUnlock(&lock);
  jni_set_field(owner,"id",jv_i(id),0);
  debugPrintf("[hal-http] reporting unavailable transport for request %d via original onError(-1)\n",id);log_flush_ring();
  ((void(*)(void*,JObj*,jint,jint))on_error)(g_jni_env,owner,id,-1);
  debugPrintf("[hal-http] original onError returned for request %d\n",id);log_flush_ring();
  if(bully_jni_exception_pending()){jni_exception_report("andHttp.onError");log_flush_ring();return -2;}
 }
 return 0;
}
