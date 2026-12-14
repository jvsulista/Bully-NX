/* Match the path returned by b_dladdr and consumed by the real plugin loader. */
#include "bully_lib_path.h"
#include "bully_archive_paths.h"
#include "util.h"
#include <stdio.h>
#include "dcr_path.h"
#include "error.h"
#include <string.h>
const char *port_path_fixup(const char *real,char *out,size_t cap){
 int index=bully_archive_alias(real);
 if(index){
  const char *leaf=strrchr(bully_archive_guest(index),'/');
  char mapped[DCR_PATH_MAX];
  int n=snprintf(mapped,sizeof mapped,"%s/obb/%s",dcr_game_root(),leaf+1);
  if(n<0||(size_t)n>=sizeof mapped||(size_t)n>=cap)fatal_error("Invalid OBB alias path");
  debugPrintf("[obb-alias] %s -> %s\n",real,mapped);log_flush_ring();
  memcpy(out,mapped,(size_t)n+1);return out;
 }
 char path[DCR_PATH_MAX];
 int rc=bully_lib_path(dcr_game_root(),"/data/app/" PORT_PACKAGE "-1/lib/arm",real,path,sizeof path);
 if(!rc)return real;
 if(rc<0||strlen(path)>=cap)fatal_error("Invalid guest native-library path");
 memcpy(out,path,strlen(path)+1);return out;
}
