#include "bully_egl_attrs.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 int32_t good[]={0x3024,8,0x3038},bad[]={0x3024,8},none[]={0x3038},value[]={0x3024,0x3038};
 assert(bully_egl_attrs_valid(NULL,0));
 assert(!bully_egl_attrs_valid(NULL,1));
 assert(bully_egl_attrs_valid(good,3));
 assert(!bully_egl_attrs_valid(good,2));
 assert(!bully_egl_attrs_valid(bad,2));
 assert(bully_egl_attrs_valid(none,1));
 assert(!bully_egl_attrs_valid(value,2));
 assert(!bully_egl_attrs_valid(good,64));
 puts("EGL attribute bounds tests passed");return 0;
}
