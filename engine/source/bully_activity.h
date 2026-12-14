#ifndef BULLY_ACTIVITY_H
#define BULLY_ACTIVITY_H
#include "so_util.h"
/* Execute the original NvEventQueueActivity APK initialization subphase.
 * Does not claim to execute the complete Java onCreate or launch gameplay. */
int bully_activity_assets_start(so_module *game);
int bully_activity_preload(so_module *game,so_module *loader);
int bully_activity_hal_context(void);
int bully_activity_launch_hal(so_module *game);
#endif
