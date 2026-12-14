#include "bully_hal_asset_path.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void){
 char path[512];
 assert(!bully_hal_asset_path("app_data","xml",path,sizeof path)&&!strcmp(path,"xml/app_data.xml"));
 assert(!bully_hal_asset_path("socialClubAssets","json",path,sizeof path)&&!strcmp(path,"json/socialClubAssets.json"));
 assert(!bully_hal_asset_path("audio_data","XML",path,sizeof path)&&!strcmp(path,"xml/audio_data.XML"));
 assert(!bully_hal_asset_path("atlas","png",path,sizeof path)&&!strcmp(path,"images/atlas.png"));
 assert(!bully_hal_asset_path("assetfile","txt",path,sizeof path)&&!strcmp(path,"assetfile.txt"));
 assert(bully_hal_asset_path("../x","xml",path,sizeof path));
 assert(bully_hal_asset_path("/x","json",path,sizeof path));
 assert(bully_hal_asset_path("x","../xml",path,sizeof path));
 assert(bully_hal_asset_path("app_data","xml",path,4));
 puts("HAL asset mapping and bounds passed");return 0;
}
