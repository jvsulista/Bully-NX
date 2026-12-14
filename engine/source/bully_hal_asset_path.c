/* andFile.getFile's original DEX replaces its first argument with a folder
 * selected by extension. Match the case-sensitive APK member name. */
#include "bully_hal_asset_path.h"
#include <string.h>
#include <strings.h>
#include <stdio.h>
static int safe(const char *s){
 if(!s||!*s||strlen(s)>220||strstr(s,"..")||strchr(s,'\\')||strchr(s,':')||s[0]=='/')return 0;
 for(const unsigned char *p=(const unsigned char*)s;*p;p++)if(*p<32||*p==127)return 0;
 return 1;
}
int bully_hal_asset_path(const char *name,const char *ext,char *out,size_t cap){
 if(!out||!cap||!safe(name)||!safe(ext)||strchr(ext,'/')||strchr(ext,'.')||strlen(ext)>16)return -1;
 const char *prefix=!strcasecmp(ext,"xml")?"xml/":!strcasecmp(ext,"json")?"json/":!strcasecmp(ext,"png")?"images/":"";
 int n=snprintf(out,cap,"%s%s.%s",prefix,name,ext);
 return n<0||(size_t)n>=cap?-1:0;
}
