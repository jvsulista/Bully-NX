#ifndef BULLY_ASSETS_H
#define BULLY_ASSETS_H
#include <stddef.h>
#include <stdint.h>
void *bully_asset_open_apk(const char *apk,const char *name,int mode);
void *b_AAssetManager_fromJava(void *env,void *obj);
void *b_AAssetManager_open(void *manager,const char *name,int mode);
void b_AAsset_close(void *asset);
int32_t b_AAsset_getLength(void *asset);
int32_t b_AAsset_getRemainingLength(void *asset);
int b_AAsset_read(void *asset,void *buf,size_t count);
int32_t b_AAsset_seek(void *asset,int32_t offset,int whence);
#endif
