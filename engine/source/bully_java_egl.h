#ifndef BULLY_JAVA_EGL_H
#define BULLY_JAVA_EGL_H
#include "jni.h"
jvalue bully_j_egl(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_egl_constant(JObj*,const JField*);
#endif
