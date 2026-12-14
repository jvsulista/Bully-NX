/* Read-only NDK asset API backed by the player's APK. No guest code. */
#include "bully_assets.h"
#include "dcr_setup.h"
#include "dcr_path.h"
#include "jni.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define ASSET_CAP (32u * 1024u * 1024u)
typedef struct { unsigned char *bytes; size_t size,pos; } BullyAsset;
static const char manager_token=0;
void *bully_asset_open_apk(const char *apk,const char *name,int mode) {
  if (!apk || !*apk || !name || !*name || name[0]=='/' || mode<0 || mode>3) return NULL;
  /* ZIP lookup, not filesystem extraction. Reject parent traversal. */
  if (strstr(name,"..") || strchr(name,'\\')) return NULL;
  char entry[512];
  int len=snprintf(entry,sizeof entry,"assets/%s",name);
  if (len<0 || (size_t)len>=sizeof entry) return NULL;
  mz_zip_archive z={0};
  if (!mz_zip_reader_init_file(&z,apk,0)) return NULL;
  int i=mz_zip_reader_locate_file(&z,entry,NULL,MZ_ZIP_FLAG_CASE_SENSITIVE);
  mz_zip_archive_file_stat st;
  BullyAsset *a=NULL;
  if(i>=0 && mz_zip_reader_file_stat(&z,(mz_uint)i,&st) && !st.m_is_directory && st.m_uncomp_size<=ASSET_CAP) {
    size_t n=0;
    unsigned char *p=mz_zip_reader_extract_to_heap(&z,(mz_uint)i,&n,0);
    if(p && n==st.m_uncomp_size) {
      a=calloc(1,sizeof *a);
      if(a) {a->bytes=p; a->size=n;} else mz_free(p);
    } else if(p) mz_free(p);
  }
  mz_zip_reader_end(&z);
  return a;
}
void *b_AAssetManager_fromJava(void *env,void *obj) {
  if(!env || !obj || !jni_is(obj,"android/content/res/AssetManager")) return NULL;
  const char *apk=dcr_apk_path();
  if(!apk || !*apk) return NULL;
  return (void *)&manager_token;
}
void *b_AAssetManager_open(void *manager,const char *name,int mode) {
  if(manager!=&manager_token) return NULL;
  return bully_asset_open_apk(dcr_apk_path(),name,mode);
}
void b_AAsset_close(void *asset) {
  BullyAsset *a=asset;
  if(a) {mz_free(a->bytes); free(a);}
}
int32_t b_AAsset_getLength(void *asset) {
  BullyAsset *a=asset; return a?(int32_t)a->size:-1;
}
int32_t b_AAsset_getRemainingLength(void *asset) {
  BullyAsset *a=asset; return a?(int32_t)(a->size-a->pos):-1;
}
int b_AAsset_read(void *asset,void *buf,size_t count) {
  BullyAsset *a=asset;
  if(!a || (!buf && count)) return -1;
  size_t left=a->size-a->pos;
  if(count>left) count=left;
  if(count) memcpy(buf,a->bytes+a->pos,count);
  a->pos+=count;
  return (int)count;
}
int32_t b_AAsset_seek(void *asset,int32_t offset,int whence) {
  BullyAsset *a=asset;
  if(!a) return -1;
  int64_t base;
  switch(whence) {case SEEK_SET:base=0;break;case SEEK_CUR:base=a->pos;break;case SEEK_END:base=a->size;break;default:return -1;}
  int64_t next=base+offset;
  if(next<0 || next>(int64_t)a->size) return -1;
  a->pos=(size_t)next;
  return (int32_t)next;
}
