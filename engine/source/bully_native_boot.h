#ifndef BULLY_NATIVE_BOOT_H
#define BULLY_NATIVE_BOOT_H
#include "so_util.h"
#include "bully_boot_sequence.h"
/* Development hardware qualification only. Call after all original APK
 * validation, staging, relocation and import resolution have succeeded. */
int bully_native_boot(so_module *modules[BULLY_MODULE_COUNT]);
#endif
