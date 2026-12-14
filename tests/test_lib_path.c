#include "bully_lib_path.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
 char p[256];const char *root="sdmc:/switch/Bully-NX",*g="/data/app/com.rockstargames.bully-1/lib/arm";
 assert(bully_lib_path(root,g,g,p,sizeof p)==1&&!strcmp(p,"sdmc:/switch/Bully-NX/native"));
 assert(bully_lib_path(root,g,"/data/app/com.rockstargames.bully-1/lib/arm/libBully.so",p,sizeof p)==1&&!strcmp(p,"sdmc:/switch/Bully-NX/native/libBully.so"));
 assert(bully_lib_path(root,g,"sdmc:/switch/Bully-NX/./libcleo.so",p,sizeof p)==1&&!strcmp(p,"sdmc:/switch/Bully-NX/native/libcleo.so"));
 assert(bully_lib_path(root,g,"sdmc:/switch/Bully-NX/./",p,sizeof p)==1&&!strcmp(p,"sdmc:/switch/Bully-NX/native"));
 assert(bully_lib_path(root,g,"/data/app/com.rockstargames.bully-1/lib/arm/../base.apk",p,sizeof p)<0);
 assert(bully_lib_path(root,g,"/data/app/com.rockstargames.bully-1/lib/arm64",p,sizeof p)==0);
 assert(bully_lib_path(root,g,g,p,4)<0);
 puts("Native library directory translation tests passed");return 0;
}
