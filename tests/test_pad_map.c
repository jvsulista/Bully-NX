#include "bully_pad_map.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void){
 BullyPad p;float s[]={0.5f,1.0f,-0.25f,-1.0f};
 bully_pad_map(&p,1,BPAD_SOUTH|BPAD_NORTH|BPAD_L|BPAD_UP|BPAD_R3|BPAD_LT,s);
 assert(p.type==0&&p.buttons==(1|8|64|256|8192));
 assert(p.axes[0]==0.5f&&p.axes[1]==-1.0f&&p.axes[2]==-0.25f&&p.axes[3]==1.0f);
 assert(p.axes[4]==1.0f&&p.axes[5]==0.0f);
 bully_pad_map(&p,1,BPAD_RT,s);assert(!p.buttons&&p.axes[5]==1.0f);
 bully_pad_map(&p,0,0xffff,s);assert(p.type==-1&&!p.buttons);
 for(int i=0;i<6;i++)assert(p.axes[i]==0);
 s[0]=NAN;s[1]=2;bully_pad_map(&p,1,0,s);assert(p.axes[0]==0&&p.axes[1]==-1);
 puts("controller map: masks, polarity, digital triggers and disconnect passed");return 0;
}
