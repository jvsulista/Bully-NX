#ifndef BULLY_HAL_CONTEXT_H
#define BULLY_HAL_CONTEXT_H
#include "jni.h"
int bully_hal_context_prepare(JObj *activity);
jvalue bully_j_hal_context(JObj*,const jvalue*,const JMethod*);
#endif
