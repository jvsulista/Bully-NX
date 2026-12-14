#ifndef BULLY_APP_INFO_H
#define BULLY_APP_INFO_H
#include "jni.h"
jvalue bully_j_application_info(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_package_path(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_package_manager(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_application_context(JObj*,const jvalue*,const JMethod*);
#endif
