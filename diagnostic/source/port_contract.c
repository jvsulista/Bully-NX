/* Required android32 contracts for the non-executing diagnostic.
 * Empty import/handler tables are intentional: never call guest code.
 * This is not the production Bully JNI implementation. */
#include "jni.h"
#include "imports.h"
#include "rt_boot.h"
#include "rt_cfg.h"
#include "dcr_setup.h"
#include "watchdog.h"
const JMethodDef jni_method_defs[] = {{0}};
const JFieldDef jni_field_defs[] = {{0}};
const char *const jni_class_supers[][2] = {{0}};
const char *const jni_missing_classes[] = {0};
DynLibFunction dcr_imports[] = {{.symbol = "", .func = 0}};
int dcr_imports_count = 0;
const RtSetupPlan port_setup_plan = {0};
uint64_t dcr_boot_frames(void) { return 0; }
int port_load(const char *apk) { (void)apk; return -1; }
void port_run(void) { /* unreachable: no guest execution */ }
void dcr_config_load(void) { /* diagnostic does not modify config */ }
