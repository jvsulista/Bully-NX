/* Narrow platform query used by AppPreloadDataFile. In the inspected APK,
 * bully.ServiceAppCommand delegates unrecognized commands to bully_base and
 * WarMedia. WarMedia returns false for IsAmazonBuild. This is not a license,
 * purchase, entitlement, DRM, signature, or download-completion result. */
#include "bully_activity_service.h"
#include "util.h"
#include <string.h>
jvalue bully_j_service_command(JObj *o,const jvalue *a,const JMethod *m){
 (void)m;
 if(!o||!jni_is(o,"com/wardrumstudios/utils/WarMedia")||
    !a||!a[0].l||!a[1].l){
  jni_throw("java/lang/IllegalArgumentException","ServiceAppCommand requires strings");
  return jv_z(0);
 }
 const char *command=jni_utf(a[0].l),*argument=jni_utf(a[1].l);
 if(command&&argument&&!strcmp(command,"IsAmazonBuild")&&!argument[0]){
  debugPrintf("[activity-service] IsAmazonBuild: original non-Amazon platform branch\n");
  log_flush_ring();return jv_z(0);
 }
 debugPrintf("[activity-service] unimplemented service command: %s\n",command?command:"(null)");
 log_flush_ring();
 jni_throw("java/lang/UnsupportedOperationException","Original Android service is not implemented");
 return jv_z(0);
}
