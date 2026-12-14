/* User-controlled pointer for the experimental HAL frontend. Only activate a
 * visible, enabled original andButton in response to a real input edge.
 * No automatic clicks, authentication results or keyboard credentials. */
#include "bully_hal_input.h"
#include "bully_hal_views.h"
#include "bully_hal_render.h"
#include "bully_pad_map.h"
#include "rt_window.h"
#include "dcr_time.h"
#include "util.h"
#include <switch.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
static uintptr_t click;
static float x,y;
static int visible,initialized,armed,previous_touch;
static uint32_t previous_buttons;
static uint64_t last;
int bully_gamepad_snapshot(BullyPad*);
int bully_jni_exception_pending(void);
int bully_hal_input_prepare(so_module *game){
 if(!game||game->state!=SO_SEALED||!game->inited||click)return -1;
 uintptr_t a=so_try_find_addr_rx(game,"Java_com_rockstargames_hal_andButton_onClick");
 uintptr_t p=a&~(uintptr_t)1,b=(uintptr_t)game->load_virtbase;
 if(!a||a!=b+0x34440du||p<b||so_find_module_by_addr((void*)p)!=game)return -1;
 uint64_t off=p-b;int executable=0;
 for(int i=0;i<game->phnum;i++){
  const Elf32_Phdr *s=&game->phdr[i];
  if(s->p_type==PT_LOAD&&(s->p_flags&PF_X)&&off>=s->p_vaddr&&off+2<=(uint64_t)s->p_vaddr+s->p_memsz)executable=1;
 }
 if(!executable)return -1;
 hidInitializeTouchScreen();click=a;return 0;
}
static float clamp(float v,float max){return fmaxf(0,fminf(v,max));}
int bully_hal_input_poll(void){
 if(!click||!bully_hal_render_active()){armed=0;last=0;return 0;}
 int w,h;dcr_window_size(&w,&h);if(w<=0||h<=0)return -1;
 if(!initialized){x=w*.5f;y=h*.5f;initialized=1;}
 uint64_t now=dcr_monotonic_ns();
 float dt=last&&now>=last?fminf((float)(now-last)/1e9f,.05f):0;last=now;
 BullyPad p={0};bully_gamepad_snapshot(&p);
 HidTouchScreenState t={0};int touching=hidGetTouchScreenStates(&t,1)>0&&t.count>0;
 float ox=x,oy=y;int oldvisible=visible;
 if(touching){x=clamp((float)t.touches[0].x*w/1280.f,w-1);y=clamp((float)t.touches[0].y*h/720.f,h-1);visible=1;}
 else{
  float dx=fabsf(p.axes[0])>.18f?p.axes[0]:0,dy=fabsf(p.axes[1])>.18f?p.axes[1]:0;
  if(p.buttons&BPAD_LEFT)dx=-1;if(p.buttons&BPAD_RIGHT)dx=1;
  if(p.buttons&BPAD_UP)dy=-1;if(p.buttons&BPAD_DOWN)dy=1;
  if(dx||dy){visible=1;x=clamp(x+dx*w*.55f*dt,w-1);y=clamp(y+dy*w*.55f*dt,h-1);}
 }
 /* Require a neutral sample when taking ownership, so a held button or
  * finger from the boot screen cannot activate a new screen. */
 uint32_t confirm=BPAD_EAST|BPAD_SOUTH;
 int activate=armed&&((touching&&!previous_touch)||((p.buttons&confirm)&&!(previous_buttons&confirm)));
 if(!(p.buttons&confirm)&&!touching)armed=1;
 previous_buttons=p.buttons;previous_touch=touching;
 if(x!=ox||y!=oy||visible!=oldvisible)bully_hal_views_invalidate();
 if(!activate)return 0;
 visible=1;bully_hal_views_invalidate();
 JObj *button=bully_hal_views_hit_button(x,y,w,h);
 if(!button)return 0;
 jint handle=jni_get_field(button,"handle").i;
 debugPrintf("[hal-input] user activated original button handle=%d\n",handle);log_flush_ring();
 ((void(*)(void*,JObj*,jint))click)(g_jni_env,button,handle);
 jni_release(button);
 if(bully_jni_exception_pending()){jni_exception_report("andButton.onClick");log_flush_ring();return -2;}
 return 0;
}
void bully_hal_cursor_draw(void){
 if(!visible)return;
 bully_hal_render_rect(x-7,y-1,15,3,0xff000000u,1);
 bully_hal_render_rect(x-1,y-7,3,15,0xff000000u,1);
 bully_hal_render_rect(x-6,y,13,1,0xffffffffu,1);
 bully_hal_render_rect(x,y-6,1,13,0xffffffffu,1);
}
