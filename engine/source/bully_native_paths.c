/* Match the path returned by b_dladdr and consumed by the real plugin loader. */
#include "bully_lib_path.h"
#include "dcr_path.h"
#include "error.h"
#include <string.h>
const char *port_path_fixup(const char *real,char *out,size_t cap){
 char path[DCR_PATH_MAX];
 int rc=bully_lib_path(dcr_game_root(),"/data/app/" PORT_PACKAGE "-1/lib/arm",real,path,sizeof path);
 if(!rc)return real;
 if(rc<0||strlen(path)>=cap)fatal_error("Invalid guest native-library path");
 memcpy(out,path,strlen(path)+1);return out;
}
