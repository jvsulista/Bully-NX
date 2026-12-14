#ifndef BULLY_HAL_HTTP_H
#define BULLY_HAL_HTTP_H
#include "jni.h"
#include "so_util.h"
int bully_hal_http_prepare(so_module *game);
int bully_hal_http_poll(void);
jvalue bully_j_hal_http(JObj*,const jvalue*,const JMethod*);
void bully_hal_http_stop(void);
#endif
