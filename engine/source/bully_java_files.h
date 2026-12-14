#ifndef BULLY_JAVA_FILES_H
#define BULLY_JAVA_FILES_H
#include "jni.h"
jvalue bully_j_file_ctor(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_file_name(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_file_parent(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_file_list(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_file_absolute(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_file_mkdir(JObj*,const jvalue*,const JMethod*);
#endif
