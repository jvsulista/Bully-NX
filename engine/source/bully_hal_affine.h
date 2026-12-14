#ifndef BULLY_HAL_AFFINE_H
#define BULLY_HAL_AFFINE_H
#include <math.h>
typedef struct {float a,b,c,d,x,y;} HalAffine;
static inline HalAffine ha_identity(void){return (HalAffine){1,0,0,1,0,0};}
static inline HalAffine ha_compose(HalAffine p,HalAffine q){
 return (HalAffine){p.a*q.a+p.c*q.b,p.b*q.a+p.d*q.b,p.a*q.c+p.c*q.d,p.b*q.c+p.d*q.d,p.a*q.x+p.c*q.y+p.x,p.b*q.x+p.d*q.y+p.y};
}
static inline void ha_point(HalAffine m,float x,float y,float *u,float *v){*u=m.a*x+m.c*y+m.x;*v=m.b*x+m.d*y+m.y;}
static inline int ha_inverse_point(HalAffine m,float x,float y,float *u,float *v){
 float det=m.a*m.d-m.b*m.c;if(!isfinite(det)||fabsf(det)<1e-8f)return 0;
 x-=m.x;y-=m.y;*u=(m.d*x-m.c*y)/det;*v=(-m.b*x+m.a*y)/det;return isfinite(*u)&&isfinite(*v);
}
/* Java loading-layout origin; do not apply it to the entire retained tree.
 * V0.127 hardware root x=-1280 caused the regression. */
static inline float ha_loading_origin_x(float x,float width){return x-width;}
#endif
