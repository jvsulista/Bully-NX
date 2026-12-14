#ifndef BULLY_HAL_VIEWS_H
#define BULLY_HAL_VIEWS_H
#include "jni.h"
#include "so_util.h"
jvalue bully_j_hal_view(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_hal_image(JObj*,const jvalue*,const JMethod*);
int bully_hal_views_dirty(void);
int bully_hal_views_draw(int width,int height);
void bully_hal_views_invalidate(void);
JObj *bully_hal_views_hit_button(float x,float y,int w,int h);
int bully_hal_views_prepare(so_module *game);
int bully_hal_views_dispatch_attachments(void);
#endif
