#include "bully_egl_attrs.h"
int bully_egl_attrs_valid(const int32_t *a,size_t n){
 if(!a)return n==0;
 if(!n||n>63)return 0;
 for(size_t i=0;i<n;){
  if(a[i]==0x3038)return 1;
  if(n-i<2)return 0;
  i+=2;
 }
 return 0;
}
