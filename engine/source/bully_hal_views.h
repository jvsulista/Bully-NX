#ifndef BULLY_HAL_VIEWS_H
#define BULLY_HAL_VIEWS_H
#include "jni.h"
jvalue bully_j_hal_view(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_hal_image(JObj*,const jvalue*,const JMethod*);
#endif
