#ifndef BULLY_HAL_PREFS_H
#define BULLY_HAL_PREFS_H
#include "jni.h"
int bully_hal_prefs_init(JObj *context);
jvalue bully_j_hal_prefs(JObj*,const jvalue*,const JMethod*);
#endif
