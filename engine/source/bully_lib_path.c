#include "bully_lib_path.h"
#include <string.h>
#include <stdio.h>
int bully_lib_path(const char *root,const char *guest_dir,const char *path,char *out,size_t cap){
 if(!root||!*root||!guest_dir||!path||!out||!cap)return -1;
 size_t d=strlen(guest_dir),r=strlen(root);const char *tail=NULL;
 if(!strncmp(path,guest_dir,d)&&(path[d]=='/'||!path[d]))tail=path+d;
 else if(!strncmp(path,root,r)&&!strncmp(path+r,"/./",3))tail=path+r+2;
 else return 0;
 while(*tail=='/')tail++;
 if(*tail&&(strchr(tail,'/')||strchr(tail,'\\')||strchr(tail,':')||!strcmp(tail,".")||!strcmp(tail,"..")))return -1;
 int n=snprintf(out,cap,"%s/native%s%s",root,*tail?"/":"",tail);
 return n<0||(size_t)n>=cap?-1:1;
}
