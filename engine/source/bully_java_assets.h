#ifndef BULLY_JAVA_ASSETS_H
#define BULLY_JAVA_ASSETS_H
#include "jni.h"
jvalue bully_j_open_asset(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_stream_read(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_stream_available(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_stream_close(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_stream_skip(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_stream_mark(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_stream_reset(JObj*,const jvalue*,const JMethod*);
jvalue bully_j_stream_mark_supported(JObj*,const jvalue*,const JMethod*);
#endif
