#ifndef BULLY_GAMEPAD_H
#define BULLY_GAMEPAD_H
#include "jni.h"
int bully_gamepad_init(void);
jvalue bully_j_gamepad(JObj*,const jvalue*,const JMethod*);
#endif
