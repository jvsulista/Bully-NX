#ifndef BULLY_HAL_ATLAS_H
#define BULLY_HAL_ATLAS_H
#include "jni.h"
JObj *bully_atlas_cache_new(void);
jvalue bully_j_atlas(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_bitmap(JObj*,const jvalue*,const JMethod*);
#endif
