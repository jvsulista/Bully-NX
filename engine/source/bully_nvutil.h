#ifndef BULLY_NVUTIL_H
#define BULLY_NVUTIL_H
#include "jni.h"
int bully_nvutil_prepare(JObj *activity);
jvalue bully_j_nvutil(JObj*,const jvalue*,const JMethod*);
#endif
