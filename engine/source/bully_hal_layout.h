#ifndef BULLY_HAL_LAYOUT_H
#define BULLY_HAL_LAYOUT_H
#include "jni.h"
JObj *bully_hal_layout_new(JObj *activity);
jvalue bully_j_hal_layout(JObj*,const jvalue*,const JMethod*);
#endif
