#include "bully_jni_registry.h"
#include <assert.h>
#include <stdio.h>
static BullyNativeRegistry r;
static char cls,other,one,two,three;
int main(void){
 BullyNativeMethod m[]={{"init","()V",&one},{"init","(Z)Z",&two}};
 assert(bully_native_register(&r,&cls,m,2)==0&&r.count==2);
 assert(bully_native_find(&r,&cls,"init","()V")==&one);
 assert(bully_native_find(&r,&cls,"init","(Z)Z")==&two);
 assert(!bully_native_find(&r,&cls,"init",NULL));
 assert(!bully_native_find(&r,&cls,"init","(I)Z"));
 assert(bully_native_register(&r,&other,m,1)==0&&r.count==3);
 BullyNativeMethod bad[]={{"init","()V",&three},{"broken","()V",NULL}};
 assert(bully_native_register(&r,&cls,bad,2)<0&&r.count==3);
 assert(bully_native_find(&r,&cls,"init","()V")==&one);
 assert(bully_native_register(&r,&cls,bad,1)==0&&r.count==3);
 assert(bully_native_find(&r,&cls,"init","()V")==&three);
 bully_native_unregister(&r,&cls);
 assert(r.count==1&&!bully_native_find(&r,&cls,"init","()V"));
 assert(bully_native_find(&r,&other,"init",NULL)==&one);
 puts("JNI signature registry tests passed");return 0;
}
