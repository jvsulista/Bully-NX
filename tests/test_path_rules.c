#include "bully_path_rules.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void){
 char p[128];
 assert(bully_java_path_ok("/data/data/game/files/save..bin"));
 assert(!bully_java_path_ok("/data/data/game/../secret"));
 assert(!bully_java_path_ok("../secret"));
 assert(!bully_java_path_ok("a/.."));
 assert(!bully_java_path_ok("sdmc:/switch/other"));
 assert(!bully_java_path_ok("a\\b"));
 assert(bully_path_join(p,sizeof p,"/data/files","save.dat")==0&&!strcmp(p,"/data/files/save.dat"));
 assert(bully_path_join(p,sizeof p,"/data/files/","/save.dat")==0&&!strcmp(p,"/data/files/save.dat"));
 assert(bully_path_join(p,4,"/data/files","save.dat")<0);
 assert(bully_path_under("sdmc:/switch/Bully-NX","sdmc:/switch/Bully-NX/data"));
 assert(!bully_path_under("sdmc:/switch/Bully-NX","sdmc:/switch/Bully-NX2/data"));
 puts("Java file path checks passed");return 0;
}
