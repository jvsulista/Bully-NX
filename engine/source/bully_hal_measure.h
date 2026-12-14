#ifndef BULLY_HAL_MEASURE_H
#define BULLY_HAL_MEASURE_H
#include "jni.h"
int bully_hal_measure(JObj *view,int wrap,int *w,int *h);
void bully_hal_draw_text(JObj*,float,float,float,float,float);
#endif
