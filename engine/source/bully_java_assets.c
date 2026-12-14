/* Java AssetManager and InputStream backed by actual APK assets.
 * Never uses the OBB integrity result as proof of authorization. */
#include "bully_assets.h"
#include "bully_stream_range.h"
#include "jni.h"
#include "dcr_path.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

static void stream_close(JObj *o){
  if(o&&o->p){b_AAsset_close(o->p);o->p=NULL;}
}
jvalue bully_j_open_asset(JObj *o,const jvalue *a,const JMethod *m){
  (void)o;(void)m;
  if(!a||!a[0].l){jni_throw("java/lang/NullPointerException","asset name");return jv_l(NULL);}
  void *asset=bully_asset_open_apk(dcr_apk_path(),jni_utf(a[0].l),2);
  if(!asset){jni_throw("java/io/FileNotFoundException",jni_utf(a[0].l));return jv_l(NULL);}
  JObj *stream=jni_new("android/content/res/AssetManager$AssetInputStream");
  if(!stream){b_AAsset_close(asset);return jv_l(NULL);}
  stream->p=asset;stream->finalize=stream_close;
  stream->v[0]=0;
  return jv_l(stream);
}
static int ready(JObj *o){
  if(!o||!o->p||!jni_is(o,"android/content/res/AssetManager$AssetInputStream")){
    jni_throw("java/io/IOException","Asset stream closed or invalid");return 0;
  }
  return 1;
}
jvalue bully_j_stream_read(JObj *o,const jvalue *a,const JMethod *m){
  if(!ready(o))return jv_i(-1);
  if(!strcmp(m->sig,"()I")){
    unsigned char b;
    int r=b_AAsset_read(o->p,&b,1);
    if(r<0)jni_throw("java/io/IOException","asset read failed");
    return jv_i(r==1?b:-1);
  }
  if(!a||!a[0].l){jni_throw("java/lang/NullPointerException","byte array");return jv_i(-1);}
  JObj *array=a[0].l;
  if(!jni_is(array,"[B")||array->kind!=JK_ARRAY||array->a.elem!='B'){
    jni_throw("java/lang/IllegalArgumentException","byte array required");return jv_i(-1);
  }
  int off=0,len=array->a.len;
  if(!strcmp(m->sig,"([BII)I")){off=a[1].i;len=a[2].i;}
  if(!bully_stream_range(array->a.len,off,len)){
    jni_throw("java/lang/IndexOutOfBoundsException","byte array range");return jv_i(-1);
  }
  if(!len)return jv_i(0);
  if(!array->a.data){jni_throw("java/lang/OutOfMemoryError","byte array");return jv_i(-1);}
  int r=b_AAsset_read(o->p,(unsigned char*)array->a.data+off,(size_t)len);
  if(r<0)jni_throw("java/io/IOException","asset read failed");
  return jv_i(r>0?r:-1);
}
jvalue bully_j_stream_available(JObj *o,const jvalue *a,const JMethod *m){
  (void)a;(void)m;return jv_i(ready(o)?b_AAsset_getRemainingLength(o->p):0);
}
jvalue bully_j_stream_close(JObj *o,const jvalue *a,const JMethod *m){
  (void)a;(void)m;
  if(o&&jni_is(o,"android/content/res/AssetManager$AssetInputStream"))stream_close(o);
  return jv_none();
}
jvalue bully_j_stream_skip(JObj *o,const jvalue *a,const JMethod *m){
  (void)m;if(!ready(o)||!a||a[0].j<=0)return jv_j(0);
  int32_t left=b_AAsset_getRemainingLength(o->p);
  if(left<0){jni_throw("java/io/IOException","asset skip failed");return jv_j(0);}
  int32_t count=a[0].j>left?left:(int32_t)a[0].j;
  if(b_AAsset_seek(o->p,count,SEEK_CUR)<0){jni_throw("java/io/IOException","asset seek failed");return jv_j(0);}
  return jv_j(count);
}
jvalue bully_j_stream_mark(JObj *o,const jvalue *a,const JMethod *m){
  (void)a;(void)m;
  if(ready(o))o->v[0]=b_AAsset_seek(o->p,0,SEEK_CUR);
  return jv_none();
}
jvalue bully_j_stream_reset(JObj *o,const jvalue *a,const JMethod *m){
  (void)a;(void)m;
  if(ready(o)&&b_AAsset_seek(o->p,(int32_t)o->v[0],SEEK_SET)<0)
    jni_throw("java/io/IOException","asset reset failed");
  return jv_none();
}
jvalue bully_j_stream_mark_supported(JObj *o,const jvalue *a,const JMethod *m){
  (void)a;(void)m;return jv_z(o&&jni_is(o,"android/content/res/AssetManager$AssetInputStream"));
}
