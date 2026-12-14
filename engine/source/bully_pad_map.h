#ifndef BULLY_PAD_MAP_H
#define BULLY_PAD_MAP_H
#include <stdint.h>
enum BullyPhysicalButton { BPAD_SOUTH=1u<<0,BPAD_EAST=1u<<1,BPAD_WEST=1u<<2,BPAD_NORTH=1u<<3,
 BPAD_START=1u<<4,BPAD_BACK=1u<<5,BPAD_L=1u<<6,BPAD_R=1u<<7,
 BPAD_UP=1u<<8,BPAD_DOWN=1u<<9,BPAD_LEFT=1u<<10,BPAD_RIGHT=1u<<11,
 BPAD_L3=1u<<12,BPAD_R3=1u<<13,BPAD_LT=1u<<14,BPAD_RT=1u<<15 };
typedef struct {int type;uint32_t buttons;float axes[6];} BullyPad;
void bully_pad_map(BullyPad *out,int connected,uint32_t physical,const float sticks[4]);
#endif
