#ifndef BULLY_APP_INFO_H
#define BULLY_APP_INFO_H
#include "jni.h"
#include "bully_manifest.h"
jvalue bully_j_application_info(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_package_path(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_package_manager(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_application_context(JObj*,const jvalue*,const JMethod*);
int bully_read_manifest(BullyManifest *out);
jvalue bully_j_package_info(JObj*,const jvalue*,const JMethod*);
#endif
