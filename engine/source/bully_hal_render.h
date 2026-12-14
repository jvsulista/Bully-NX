#ifndef BULLY_HAL_RENDER_H
#define BULLY_HAL_RENDER_H
#include "jni.h"
#include "bully_hal_affine.h"
/* Only the HAL owner thread draws, before the native 3D surface takes over. */
int bully_hal_render_frame(void);
void bully_hal_render_stop(void);
void bully_hal_render_rect(float x,float y,float w,float h,unsigned argb,float opacity);
void bully_hal_render_image(JObj *image,float x,float y,float w,float h,float opacity);
void bully_hal_render_clip(int x,int y,int w,int h);
void bully_hal_render_glyph(const unsigned char *pixels,int w,int h,float x,float y,unsigned argb,float opacity);
int bully_hal_render_active(void);
void bully_hal_render_matrix(HalAffine m);
#endif
