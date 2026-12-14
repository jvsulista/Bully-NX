#ifndef BULLY_HAL_LOOP_H
#define BULLY_HAL_LOOP_H
#include "jni.h"
#include "so_util.h"
int bully_hal_loop_prepare(so_module *game,JObj *wrapper);
int bully_hal_loop_run(void);
jvalue bully_j_hal_schedule(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_hal_thread(JObj*,const jvalue*,const JMethod*);
#endif
