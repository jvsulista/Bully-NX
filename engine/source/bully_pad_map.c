#include "bully_pad_map.h"
#include <string.h>
#include <math.h>
static float clamp(float f){if(!isfinite(f))return 0;return f>1?1:f< -1?-1:f;}
void bully_pad_map(BullyPad *out,int connected,uint32_t physical,const float sticks[4]){
 if(!out)return;
 memset(out,0,sizeof *out);
 out->type=-1;
 if(!connected||!sticks)return;
 /* WarGamepad generic device type 0, Xbox-style positional bit mask.
  * DEX maps Android axes X/Y/Z/RZ to slots 0..3, triggers to 4..5.
  * Android Y down, libnx Y up. Triggers on Switch are digital. */
 out->type=0;
 out->buttons=physical&0x3fffu;
 out->axes[0]=clamp(sticks[0]);out->axes[1]=-clamp(sticks[1]);
 out->axes[2]=clamp(sticks[2]);out->axes[3]=-clamp(sticks[3]);
 out->axes[4]=(physical&BPAD_LT)?1.0f:0.0f;
 out->axes[5]=(physical&BPAD_RT)?1.0f:0.0f;
}
