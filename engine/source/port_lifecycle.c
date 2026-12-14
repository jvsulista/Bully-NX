/* Required runtime contracts. No fake Java handlers; the lifecycle is not
 * enabled until real methods have been implemented. */
#include "jni.h"
#include "rt_cfg.h"
#include "watchdog.h"
const JMethodDef jni_method_defs[]={{0}};
const JFieldDef jni_field_defs[]={{0}};
const char *const jni_class_supers[][2]={
  {"com/rockstargames/bully/bully","com/rockstargames/bully/bully_base"},
  {"com/rockstargames/bully/bully_base","com/wardrumstudios/WarEngine"},
  {"com/wardrumstudios/utils/WarMedia","com/wardrumstudios/utils/WarGamepad"},
  {"com/nvidia/devtech/NvEventQueueActivity","android/app/Activity"},
  {0}
};
const char *const jni_missing_classes[]={0};
void dcr_config_load(void) {
  static const CfgOpt opts[]={
    CFG_ROW_RESOLUTION("720",CFG_HELP_RESOLUTION),
    {"performance","boost_cpu_when_loading","false","Keep stock CPU clocks.",CFG_BOOL,NULL,NULL,0,0,0,0},
    CFG_ROW_LOG_JNI(CFG_HELP_LOG_JNI,NULL)
  };
  static const CfgTable table={.opts=opts,.nopts=CFG_COUNT(opts),.version=1};
  rt_config_load(&table);
}
uint64_t dcr_boot_frames(void) {return 0;}
