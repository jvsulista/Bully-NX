#ifndef BULLY_ACTIVITY_STORAGE_H
#define BULLY_ACTIVITY_STORAGE_H
#include "jni.h"
int bully_activity_storage_prepare(JObj *activity);
jvalue bully_j_archive_name(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_game_base_dir(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_get_package_name(JObj*,const jvalue*,const JMethod*);
#endif
