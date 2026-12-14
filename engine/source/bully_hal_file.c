/* Return exactly the APK asset bytes read by andFile.getFile. Do not invent
 * XML/JSON or return a placeholder array when an asset is missing. */
#include "bully_hal_file.h"
#include "bully_hal_asset_path.h"
#include "bully_assets.h"
#include "dcr_path.h"
#include "util.h"
#include <stdint.h>
jvalue bully_j_hal_get_file(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;(void)m;
 if(!a||!a[1].l||!a[2].l||!jni_is(a[1].l,"java/lang/String")||!jni_is(a[2].l,"java/lang/String")){
  jni_throw("java/lang/IllegalArgumentException","Invalid andFile.getFile arguments");return jv_l(NULL);
 }
 char path[512];
 if(bully_hal_asset_path(jni_utf(a[1].l),jni_utf(a[2].l),path,sizeof path)){
  jni_throw("java/lang/IllegalArgumentException","Invalid HAL asset path");return jv_l(NULL);
 }
 void *asset=bully_asset_open_apk(dcr_apk_path(),path,2);
 if(!asset){debugPrintf("[hal-file] asset not found: %s\n",path);log_flush_ring();return jv_l(NULL);}
 int32_t len=b_AAsset_getLength(asset);
 JObj *arr=NULL;
 if(len>=0&&len<=32*1024*1024){
  arr=jni_array('B',len);
  if(!arr||(len&&(!arr->a.data||b_AAsset_read(asset,arr->a.data,(size_t)len)!=len))){
   jni_release(arr);arr=NULL;
  }
 }
 b_AAsset_close(asset);
 if(!arr){jni_throw("java/io/IOException","Unable to read complete HAL asset");return jv_l(NULL);}
 debugPrintf("[hal-file] %s: %d original bytes\n",path,len);log_flush_ring();
 return jv_l(arr);
}
