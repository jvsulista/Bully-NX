#include "bully_archive_paths.h"
#include <stddef.h>
#define PKG "com.rockstargames.bully"
#define OBB "/storage/emulated/0/Android/obb/" PKG "/"
const char *bully_archive_guest(int index){
 static const char *const names[]={"/data/app/" PKG "-1/base.apk",OBB "main.11." PKG ".obb",OBB "patch.11." PKG ".obb"};
 return index>=0&&index<3?names[index]:NULL;
}
uint64_t bully_archive_expected_size(int index){
 /* APK size is not fixed by this callback. APK module verification is separate. */
 return index==1?1783419053ull:index==2?1163184843ull:0;
}

#include <string.h>
int bully_archive_alias(const char *p){
 if(!p)return 0;
 for(int i=1;i<=2;i++){
  const char *suffix=strstr(bully_archive_guest(i),"/Android/");
  if(suffix&&(!strcmp(p,suffix)||(!strncmp(p,"/android/",9)&&!strcmp(p+9,suffix+9))))return i;
 }
 return 0;
}
