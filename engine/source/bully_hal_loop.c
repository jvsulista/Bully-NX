/* The DEX ActivityWrapper.addUpdateCallback posts a Runnable on the decor
 * view after 30ms; Runnable.run calls the original native runUpdateCallback.
 * Preserve that cadence, on the same owner thread as HAL main. This is NOT
 * the 3D game's frame limiter or a replacement for its render thread. */
#include "bully_hal_loop.h"
#include "dcr_time.h"
#include "rt_applet.h"
#include "util.h"
#include <switch.h>
#include <stdint.h>
#include <string.h>
static Mutex lock;
static JObj *receiver;
static uintptr_t callback;
static uint64_t deadline;
static int pending,prepared;
static unsigned delivered;
int bully_jni_exception_pending(void);
void *bully_jni_native_sig(const char*,const char*,const char*);
int bully_hal_loop_prepare(so_module *game,JObj *wrapper){
 if(!game||game->state!=SO_SEALED||!game->inited||!wrapper||prepared)return -1;
 uintptr_t a=(uintptr_t)bully_jni_native_sig("com/rockstargames/hal/ActivityWrapper","runUpdateCallback","()V");
 if(!a)a=so_try_find_addr_rx(game,"Java_com_rockstargames_hal_ActivityWrapper_runUpdateCallback");
 uintptr_t p=a&~(uintptr_t)1,b=(uintptr_t)game->load_virtbase;
 if(!a||p<b||so_find_module_by_addr((void*)p)!=game)return -2;
 uint64_t off=p-b;int executable=0;
 for(int i=0;i<game->phnum;i++){
  const Elf32_Phdr *s=&game->phdr[i];
  if(s->p_type==PT_LOAD&&(s->p_flags&PF_X)&&off>=s->p_vaddr&&off+2<=(uint64_t)s->p_vaddr+s->p_memsz)executable=1;
 }
 if(!executable)return -2;
 mutexLock(&lock);receiver=jni_retain(wrapper);callback=a;prepared=1;mutexUnlock(&lock);return 0;
}
jvalue bully_j_hal_schedule(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;(void)a;(void)m;
 mutexLock(&lock);
 if(!prepared){mutexUnlock(&lock);jni_throw("java/lang/IllegalStateException","HAL callback loop is not initialized");return jv_none();}
 uint64_t now=dcr_monotonic_ns(),next=now+30000000ull;
 if(!pending||next<deadline)deadline=next;
 pending=1;
 mutexUnlock(&lock);return jv_none();
}
int bully_hal_loop_run(void){
 if(!prepared||!receiver||!callback)return -1;
 debugPrintf("[hal-loop] entering original update event loop\n");log_flush_ring();
 while(!rt_exit_requested()&&appletMainLoop()){
  rt_applet_poll();
  if(!rt_focused()){svcSleepThread(50000000ll);continue;}
  uint64_t now=dcr_monotonic_ns();
  mutexLock(&lock);int due=pending&&now>=deadline;if(due)pending=0;mutexUnlock(&lock);
  if(due){
   ((void(*)(void*,JObj*))callback)(g_jni_env,receiver);
   if(bully_jni_exception_pending()){jni_exception_report("HAL.runUpdateCallback");log_flush_ring();return -3;}
   if(++delivered==1||delivered%300==0){debugPrintf("[hal-loop] actual native callbacks delivered=%u\n",delivered);log_flush_ring();}
  }
  svcSleepThread(1000000ll);
 }
 rt_applet_stop();log_flush_ring();return 0;
}
