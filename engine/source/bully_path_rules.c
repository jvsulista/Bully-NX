#include "bully_path_rules.h"
#include <string.h>
#include <stdio.h>
int bully_java_path_ok(const char *path){
 if(!path||strlen(path)>480||strchr(path,':')||strchr(path,'\\'))return 0;
 for(const char *p=path;*p;){
  while(*p=='/')p++;
  const char *s=p;
  while(*p&&*p!='/')p++;
  if(p-s==2&&s[0]=='.'&&s[1]=='.')return 0;
 }
 return 1;
}
int bully_path_join(char *out,size_t cap,const char *parent,const char *child){
 if(!out||!cap||!bully_java_path_ok(child)||!bully_java_path_ok(parent))return -1;
 if(!*parent){int n=snprintf(out,cap,"%s",child);return n<0||(size_t)n>=cap?-1:0;}
 while(*child=='/')child++;
 int n=snprintf(out,cap,"%s%s%s",parent,parent[strlen(parent)-1]=='/'?"":"/",child);
 return n<0||(size_t)n>=cap?-1:0;
}
int bully_path_under(const char *root,const char *path){
 if(!root||!*root||!path)return 0;
 size_t n=strlen(root);while(n>1&&root[n-1]=='/')n--;
 return !strncmp(root,path,n)&&(path[n]==0||path[n]=='/');
}
