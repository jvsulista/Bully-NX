#ifndef BULLY_HAL_ENTRY_H
#define BULLY_HAL_ENTRY_H
#include "jni.h"
#include "so_util.h"
/* The runMain sub-sequence observed in the APK. This is not Activity.onCreate.
 * Call only after actual app setup, original PreLoadGame and JNI_OnLoad. */
int bully_hal_preflight(so_module *game);
int bully_hal_run_main(so_module *game,JObj *wrapper,const char *language,
 const char *country,const char *version,int width,int height);
#endif
