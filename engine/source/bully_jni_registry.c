#include "bully_jni_registry.h"
#include <string.h>
static int equal(const BullyNativeEntry *e,const void *cls,const char *name,const char *sig){
 return e->cls==cls&&!strcmp(e->name,name)&&!strcmp(e->sig,sig);
}
static int valid(const BullyNativeMethod *m){
 return m->name&&m->name[0]&&strlen(m->name)<64&&m->sig&&m->sig[0]=='('&&strchr(m->sig,')')&&strlen(m->sig)<224&&m->fn;
}
int bully_native_register(BullyNativeRegistry *r,const void *cls,const BullyNativeMethod *m,size_t n){
 if(!r||!cls||(!m&&n)||n>BULLY_NATIVE_MAX||r->count>BULLY_NATIVE_MAX)return -1;
 size_t add=0;
 for(size_t i=0;i<n;i++){
  if(!valid(&m[i]))return -1;
  int found=0;
  for(size_t j=0;j<r->count;j++)if(equal(&r->entries[j],cls,m[i].name,m[i].sig)){found=1;break;}
  if(!found)for(size_t j=0;j<i;j++)if(!strcmp(m[j].name,m[i].name)&&!strcmp(m[j].sig,m[i].sig)){found=1;break;}
  if(!found)add++;
 }
 if(add>BULLY_NATIVE_MAX-r->count)return -1;
 for(size_t i=0;i<n;i++){
  size_t j=0;for(;j<r->count;j++)if(equal(&r->entries[j],cls,m[i].name,m[i].sig))break;
  if(j==r->count)r->count++;
  BullyNativeEntry *e=&r->entries[j];
  e->cls=cls;strcpy(e->name,m[i].name);strcpy(e->sig,m[i].sig);e->fn=m[i].fn;
 }
 return 0;
}
void bully_native_unregister(BullyNativeRegistry *r,const void *cls){
 if(!r||!cls)return;
 size_t n=0;
 for(size_t i=0;i<r->count;i++)if(r->entries[i].cls!=cls)r->entries[n++]=r->entries[i];
 memset(r->entries+n,0,(r->count-n)*sizeof r->entries[0]);r->count=n;
}
void *bully_native_find(const BullyNativeRegistry *r,const void *cls,const char *name,const char *sig){
 if(!r||!cls||!name)return NULL;
 void *fn=NULL;unsigned matches=0;
 for(size_t i=0;i<r->count;i++){
  const BullyNativeEntry *e=&r->entries[i];
  if(e->cls==cls&&!strcmp(e->name,name)&&(!sig||!strcmp(e->sig,sig))){fn=e->fn;matches++;}
 }
 return matches==1?fn:NULL;
}
