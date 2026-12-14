/* Real HID input exposed through the original WarGamepad polling methods.
 * One local player, handheld or player-one controller, positional mapping.
 * No touchpad emulation or fabricated touch samples. */
#include "bully_gamepad.h"
#include "bully_pad_map.h"
#include "rt_pad.h"
#include "dcr_time.h"
#include "util.h"
#include <switch.h>
#include <string.h>
static Mutex lock;
static PadState handheld,player;
static BullyPad snapshot;
static uint64_t sampled;
static int ready,last_source=-2;
int bully_gamepad_init(void){
 mutexLock(&lock);
 if(!ready){
  Result rc=rt_pad_setup(1,1);
  if(R_FAILED(rc)){mutexUnlock(&lock);return -1;}
  rt_pad_slot(&handheld,RT_PAD_HANDHELD);rt_pad_slot(&player,0);
  snapshot.type=-1;ready=1;
 }
 mutexUnlock(&lock);return 0;
}
static uint32_t convert(uint64_t b){
 uint32_t p=0;
 #define MAP(h,k) do{if(b&HidNpadButton_##h)p|=BPAD_##k;}while(0)
 /* Physical positions, not printed button letters: Switch B is south. */
 MAP(B,SOUTH);MAP(A,EAST);MAP(Y,WEST);MAP(X,NORTH);
 MAP(Plus,START);MAP(Minus,BACK);MAP(L,L);MAP(R,R);
 MAP(Up,UP);MAP(Down,DOWN);MAP(Left,LEFT);MAP(Right,RIGHT);
 MAP(StickL,L3);MAP(StickR,R3);MAP(ZL,LT);MAP(ZR,RT);
 #undef MAP
 return p;
}
static void sample(void){
 uint64_t now=dcr_monotonic_ns();
 /* Cache one consistent snapshot for the engine's consecutive axis queries.
  * 1ms maximum age; no extra frame of input latency. */
 if(sampled&&now>=sampled&&now-sampled<1000000ull)return;
 sampled=now;
 padUpdate(&handheld);padUpdate(&player);
 PadState *p=NULL;int source=-1;
 if(padIsConnected(&handheld)){p=&handheld;source=RT_PAD_HANDHELD;}
 else if(padIsConnected(&player)){p=&player;source=0;}
 float sticks[4]={0};uint64_t buttons=p?rt_pad_read(p,sticks):0;
 bully_pad_map(&snapshot,p!=NULL,convert(buttons),sticks);
 if(source!=last_source){
  debugPrintf("[bully-pad] %s\n",p?rt_pad_style_name(padGetStyleSet(p)):"disconnected");
  last_source=source;
 }
}
jvalue bully_j_gamepad(JObj *o,const jvalue *a,const JMethod *m){
 if(!o||!jni_is(o,"com/wardrumstudios/utils/WarGamepad")||!a)return jv_none();
 int player_id=a[0].i;
 if(!strcmp(m->name,"GetGamepadTrack"))return jv_i(0); /* no touchpad samples */
 if(player_id!=0)return !strcmp(m->name,"GetGamepadType")?jv_i(-1):jv_none();
 mutexLock(&lock);
 if(!ready){mutexUnlock(&lock);return !strcmp(m->name,"GetGamepadType")?jv_i(-1):jv_none();}
 sample();BullyPad p=snapshot;mutexUnlock(&lock);
 if(!strcmp(m->name,"GetGamepadType"))return jv_i(p.type);
 if(!strcmp(m->name,"GetGamepadButtons"))return jv_i((jint)p.buttons);
 if(!strcmp(m->name,"GetGamepadAxis"))return jv_f(a[1].i>=0&&a[1].i<6?p.axes[a[1].i]:0.0f);
 return jv_none();
}

int bully_gamepad_snapshot(BullyPad *out){
 if(!out)return -1;
 mutexLock(&lock);if(!ready){mutexUnlock(&lock);return -1;}
 sample();*out=snapshot;mutexUnlock(&lock);return 0;
}
