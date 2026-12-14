#!/usr/bin/env python3
"""Generate a pinned-runtime override; fail closed if its JNI block changes."""
import pathlib,sys
src,dst=map(pathlib.Path,sys.argv[1:])
s=src.read_text()
a=s.index("/* ----- natives ----- */")
b=s.index("/* ============================== the JavaVM",a)
old=s[a:b]
if old.count("static jint j_RegisterNatives(")!=1 or old.count("static jint j_UnregisterNatives(")!=1 or old.count("void *jni_native(")!=1:
    raise SystemExit("Unexpected upstream JNI natives block")
new=r'''
/* ----- natives: signature-aware, transactional registrations ----- */
#include "bully_jni_registry.h"
static BullyNativeRegistry g_native_registry;
typedef BullyNativeMethod JNINativeMethod;
static jint j_RegisterNatives(void *env,jobj_t clazz,const JNINativeMethod *m,jint n){
  JClass *k=cls_of(clazz);
  if(!k||n<0||n>BULLY_NATIVE_MAX)return JNI_ERR;
  mutexLock(&g_lock);
  int rc=bully_native_register(&g_native_registry,k,m,(size_t)n);
  mutexUnlock(&g_lock);
  if(rc){jni_throw("java/lang/UnsatisfiedLinkError","Invalid or full native registration");return JNI_ERR;}
  debugPrintf("[jni] RegisterNatives %s: %d method(s)\n",k->name,(int)n);
  return JNI_OK;
}
static jint j_UnregisterNatives(void *env,jobj_t clazz){
  JClass *k=cls_of(clazz);
  if(!k)return JNI_ERR;
  mutexLock(&g_lock);
  bully_native_unregister(&g_native_registry,k);
  mutexUnlock(&g_lock);
  return JNI_OK;
}
void *bully_jni_native_sig(const char *cls,const char *name,const char *sig){
  if(!cls||!name)return NULL;
  JClass *k=jni_class(cls);
  mutexLock(&g_lock);
  void *fn=bully_native_find(&g_native_registry,k,name,sig);
  mutexUnlock(&g_lock);
  return fn;
}
void *jni_native(const char *cls,const char *name){
  return bully_jni_native_sig(cls,name,NULL);
}
int bully_jni_exception_pending(void){return t_exc!=NULL;}

'''
dst.write_text(s[:a]+new+s[b:])
