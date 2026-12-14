#ifndef BULLY_JNI_REGISTRY_H
#define BULLY_JNI_REGISTRY_H
#include <stddef.h>
#define BULLY_NATIVE_MAX 256
typedef struct {const char *name,*sig;void *fn;} BullyNativeMethod;
typedef struct {const void *cls;char name[64],sig[224];void *fn;} BullyNativeEntry;
typedef struct {size_t count;BullyNativeEntry entries[BULLY_NATIVE_MAX];} BullyNativeRegistry;
/* Caller serializes access. Registration is all-or-nothing. */
int bully_native_register(BullyNativeRegistry *r,const void *cls,const BullyNativeMethod *m,size_t n);
void bully_native_unregister(BullyNativeRegistry *r,const void *cls);
void *bully_native_find(const BullyNativeRegistry *r,const void *cls,const char *name,const char *sig);
#endif
