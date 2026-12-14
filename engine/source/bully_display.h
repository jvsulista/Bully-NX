#ifndef BULLY_DISPLAY_H
#define BULLY_DISPLAY_H
#include "jni.h"
jvalue bully_j_window_manager(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_window(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_display(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_display_dimension(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_display_size(JObj*,const jvalue*,const JMethod*);
#endif
