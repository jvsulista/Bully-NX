#include "bully_archive_paths.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 assert(bully_archive_alias("/Android/obb/com.rockstargames.bully/main.11.com.rockstargames.bully.obb")==1);
 assert(bully_archive_alias("/android/obb/com.rockstargames.bully/patch.11.com.rockstargames.bully.obb")==2);
 assert(bully_archive_alias("/Android/obb/com.rockstargames.bully/../patch.11.com.rockstargames.bully.obb")==0);
 assert(bully_archive_alias("/Android/obb/other/main.11.com.rockstargames.bully.obb")==0);
 assert(bully_archive_alias("/Android/obb/com.rockstargames.bully/main.11.com.rockstargames.bully.obb.tmp")==0);
 assert(bully_archive_alias(NULL)==0);
 puts("Exact stripped Android OBB aliases verified");return 0;
}
