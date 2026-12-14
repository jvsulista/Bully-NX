#ifndef BULLY_ACTIVITY_GL_H
#define BULLY_ACTIVITY_GL_H
#include "jni.h"
/* Prepare the deferred content view; never signal surfaceCreated before attach. */
int bully_activity_prepare_view(JObj *activity);
jvalue bully_j_content_view(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_surface_holder(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_activity_gl(JObj*,const jvalue*,const JMethod*);
#endif
