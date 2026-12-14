#include "bully_archive_paths.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void){
 assert(!bully_archive_guest(-1)&&!bully_archive_guest(3));
 assert(!strcmp(bully_archive_guest(0),"/data/app/com.rockstargames.bully-1/base.apk"));
 assert(!strcmp(bully_archive_guest(1),"/storage/emulated/0/Android/obb/com.rockstargames.bully/main.11.com.rockstargames.bully.obb"));
 assert(!strcmp(bully_archive_guest(2),"/storage/emulated/0/Android/obb/com.rockstargames.bully/patch.11.com.rockstargames.bully.obb"));
 assert(bully_archive_expected_size(1)==1783419053ull&&bully_archive_expected_size(2)==1163184843ull);
 assert(!bully_archive_expected_size(0)&&!bully_archive_expected_size(-1));
 puts("WarMedia archive path tests passed");return 0;
}
