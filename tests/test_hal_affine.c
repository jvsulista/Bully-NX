#include "bully_hal_affine.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static void near(float a,float b){assert(fabsf(a-b)<0.001f);}
int main(void){
 near(ha_view_origin_x(1,1280,1280),0);
 near(ha_view_origin_x(1,0,1280),-1280);
 near(ha_view_origin_x(0,25,100),25);
 near(ha_view_origin_x(1,1920,1280),640);
 HalAffine p={1,0,0,1,100,50},q={0,2,-2,0,10,20};
 HalAffine m=ha_compose(p,q);float x,y,u,w;
 ha_point(m,3,4,&x,&y);near(x,102);near(y,76);
 assert(ha_inverse_point(m,x,y,&u,&w));near(u,3);near(w,4);
 assert(!ha_inverse_point((HalAffine){0,0,0,0,0,0},1,1,&u,&w));
 ha_point(ha_identity(),42,19,&x,&y);near(x,42);near(y,19);
 puts("HAL screen origin and affine geometry passed");return 0;
}
