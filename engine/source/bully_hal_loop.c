/* The DEX ActivityWrapper.addUpdateCallback posts a Runnable on the decor
 * view after 30ms; Runnable.run calls the original native runUpdateCallback.
 * Preserve that cadence, on the same owner thread as HAL main. This is NOT
 * the 3D game's frame limiter or a replacement for its render thread. */
#include "bully_hal_loop.h"
#include "bully_hal_tasks.h"
#include "bully_hal_http.h"
#include "bully_hal_render.h"
#include "bully_hal_input.h"
#include "bully_hal_views.h"
#include "dcr_time.h"
#include "rt_applet.h"
#include "util.h"
#include <switch.h>
#include <stdint.h>
#include <string.h>
static Mutex lock;
static JObj *receiver;
static uintptr_t callback,runnable;
static JObj *runnable_class;
static BullyHalTasks tasks;
static int threads_running=1;
static uint64_t deadline;
static int pending,prepared;
static unsigned delivered,runnable_delivered;
static unsigned scheduled;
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
 uintptr_t f=so_try_find_addr_rx(game,"Java_com_rockstargames_hal_andThread_runNativeRunnable");
 uintptr_t fp=f&~(uintptr_t)1;
 if(!f||f!=b+0x349dfdu||fp<b||so_find_module_by_addr((void*)fp)!=game)return -3;
 uint64_t fo=fp-b;executable=0;
 for(int i=0;i<game->phnum;i++){
  const Elf32_Phdr *s=&game->phdr[i];
  if(s->p_type==PT_LOAD&&(s->p_flags&PF_X)&&fo>=s->p_vaddr&&fo+2<=(uint64_t)s->p_vaddr+s->p_memsz)executable=1;
 }
 if(!executable)return -3;
 JClass *klass=jni_class("com/rockstargames/hal/andThread");
 if(!klass||!klass->obj)return -3;
 if(bully_hal_http_prepare(game))return -4;
 if(bully_hal_input_prepare(game))return -5;
 if(bully_hal_views_prepare(game))return -6;
 mutexLock(&lock);receiver=jni_retain(wrapper);callback=a;runnable=f;runnable_class=klass->obj;prepared=1;mutexUnlock(&lock);return 0;
}
jvalue bully_j_hal_schedule(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;(void)a;(void)m;
 mutexLock(&lock);
 if(!prepared){mutexUnlock(&lock);jni_throw("java/lang/IllegalStateException","HAL callback loop is not initialized");return jv_none();}
 uint64_t now=dcr_monotonic_ns(),next=now+30000000ull;
 if(!pending||next<deadline)deadline=next;
 pending=1;
 unsigned count=++scheduled;mutexUnlock(&lock);
 if(count==1){debugPrintf("[hal-loop] first ActivityWrapper.addUpdateCallback requested\n");log_flush_ring();}
 return jv_none();
}
jvalue bully_j_hal_thread(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;
 mutexLock(&lock);
 if(!prepared||!a){mutexUnlock(&lock);jni_throw("java/lang/IllegalStateException","HAL thread queue not prepared");return jv_none();}
 int rc=0;
 if(!strcmp(m->name,"setRunning"))threads_running=a[0].z!=0;
 else rc=bully_hal_tasks_push(&tasks,a[0].i,dcr_monotonic_ns(),a[1].i);
 mutexUnlock(&lock);
 if(rc)jni_throw("java/lang/IllegalStateException","HAL runnable queue limit");
 return jv_none();
}
int bully_hal_loop_run(void){
 if(!prepared||!receiver||!callback)return -1;
 debugPrintf("[hal-loop] entering original update event loop\n");log_flush_ring();
 while(!rt_exit_requested()&&appletMainLoop()){
  rt_applet_poll();
  if(!rt_focused()){svcSleepThread(50000000ll);continue;}
  if(bully_hal_views_dispatch_attachments())return -8;
  if(bully_hal_render_frame())return -6;
  if(bully_hal_input_poll())return -7;
  uint64_t now=dcr_monotonic_ns();
  mutexLock(&lock);int due=pending&&now>=deadline;if(due)pending=0;mutexUnlock(&lock);
  if(due){
   if(!delivered){debugPrintf("[hal-loop] entering first native update\n");log_flush_ring();}
   ((void(*)(void*,JObj*))callback)(g_jni_env,receiver);
   if(bully_jni_exception_pending()){jni_exception_report("HAL.runUpdateCallback");log_flush_ring();return -3;}
   if(++delivered==1||delivered%300==0){debugPrintf("[hal-loop] actual native callbacks delivered=%u\n",delivered);log_flush_ring();}
  }
  for(int i=0;i<16;i++){
   int32_t id=0;
   mutexLock(&lock);int got=threads_running?bully_hal_tasks_pop(&tasks,dcr_monotonic_ns(),&id):0;mutexUnlock(&lock);
   if(got!=1)break;
   int trace=runnable_delivered<8||runnable_delivered%256==0;
   if(trace){debugPrintf("[hal-loop] entering native runnable id=%d\n",id);log_flush_ring();}
   ((void(*)(void*,JObj*,jint))runnable)(g_jni_env,runnable_class,id);
   ++runnable_delivered;
   if(trace){debugPrintf("[hal-loop] returned native runnable id=%d total=%u\n",id,runnable_delivered);log_flush_ring();}
   if(bully_jni_exception_pending()){jni_exception_report("andThread.runNativeRunnable");log_flush_ring();return -4;}
  }
  if(bully_hal_http_poll())return -5;
  svcSleepThread(1000000ll);
 }
 bully_hal_http_stop();bully_hal_render_stop();rt_applet_stop();log_flush_ring();return 0;
}
