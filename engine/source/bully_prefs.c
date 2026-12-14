#define _POSIX_C_SOURCE 200809L
#include "bully_prefs.h"
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/stat.h>

const BpEntry *bp_get(const BpStore *s,const char *key){
 if(!s||!key||s->count>BP_MAX)return NULL;
 for(unsigned i=0;i<s->count;i++)if(!strcmp(s->items[i].key,key))return &s->items[i];
 return NULL;
}
int bp_put(BpStore *s,const char *key,BpKind kind,uint32_t bits,const char *str){
 if(!s||s->count>BP_MAX||!key||strlen(key)>=BP_KEY||kind<BP_BOOL||kind>BP_STRING||
    (kind==BP_BOOL&&bits>1)||(kind==BP_STRING&&(!str||strlen(str)>=BP_TEXT)))return -1;
 BpEntry *e=NULL;
 for(unsigned i=0;i<s->count;i++)if(!strcmp(s->items[i].key,key)){e=&s->items[i];break;}
 if(!e){if(s->count==BP_MAX)return -1;e=&s->items[s->count++];}
 memset(e,0,sizeof *e);strcpy(e->key,key);e->kind=(uint8_t)kind;
 if(kind==BP_STRING)strcpy(e->text,str);else e->bits=bits;
 return 0;
}
static int read32(FILE *f,uint32_t *x){
 unsigned char b[4];if(fread(b,1,4,f)!=4)return -1;
 *x=(uint32_t)b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);return 0;
}
static int write32(FILE *f,uint32_t x){
 unsigned char b[4]={(unsigned char)x,(unsigned char)(x>>8),(unsigned char)(x>>16),(unsigned char)(x>>24)};
 return fwrite(b,1,4,f)==4?0:-1;
}
int bp_load(BpStore *s,const char *path){
 if(!s||!path)return -1;
 FILE *f=fopen(path,"rb");
 if(!f){if(errno==ENOENT){memset(s,0,sizeof *s);return 0;}return -1;}
 BpStore *tmp=calloc(1,sizeof *tmp);int rc=-1;
 unsigned char magic[4];uint32_t count;
 if(!tmp||fread(magic,1,4,f)!=4||memcmp(magic,"BP01",4)||read32(f,&count)||count>BP_MAX)goto done;
 for(uint32_t i=0;i<count;i++){
  uint32_t kind,keylen,n,bits;char key[BP_KEY],str[BP_TEXT];
  if(read32(f,&kind)||read32(f,&keylen)||read32(f,&bits)||read32(f,&n)||
     kind<BP_BOOL||kind>BP_STRING||keylen>=BP_KEY||n>=BP_TEXT||
     (kind!=BP_STRING&&n)||(kind==BP_STRING&&bits))goto done;
  if(fread(key,1,keylen,f)!=keylen||fread(str,1,n,f)!=n||
     memchr(key,0,keylen)||memchr(str,0,n))goto done;
  key[keylen]=0;str[n]=0;
  if(bp_get(tmp,key)||bp_put(tmp,key,(BpKind)kind,bits,str))goto done;
 }
 if(fgetc(f)!=EOF||ferror(f))goto done;
 *s=*tmp;rc=0;
 done:
 free(tmp);fclose(f);return rc;
}
/* Android creates SharedPreferences directories lazily. The port must do
 * the same on the real SD filesystem, without replacing existing files. */
static int ensure_parent(const char *path){
 char dir[1024];size_t n=strlen(path);
 if(n>=sizeof dir){errno=ENAMETOOLONG;return -1;}
 memcpy(dir,path,n+1);
 char *last=strrchr(dir,'/');if(!last||last==dir)return 0;*last=0;
 char *start=strchr(dir,':');start=start?start+1:dir;
 if(*start=='/')start++;
 for(char *p=start;;p++){
  if(*p!='/'&&*p!=0)continue;
  char end=*p;*p=0;
  if(p>start&&mkdir(dir,0700)){
   if(errno!=EEXIST)return -1;
   struct stat st;if(stat(dir,&st))return -1;
   if(!S_ISDIR(st.st_mode)){errno=ENOTDIR;return -1;}
  }
  *p=end;if(!end)break;
 }
 return 0;
}
int bp_save(const BpStore *s,const char *path){
 if(!s||!path||s->count>BP_MAX){errno=EINVAL;return -1;}
 char tmp[1024];int n=snprintf(tmp,sizeof tmp,"%s.tmp",path);
 if(n<0||(size_t)n>=sizeof tmp){errno=ENAMETOOLONG;return -1;}
 if(ensure_parent(path))return -2;
 FILE *f=fopen(tmp,"wb");if(!f)return -3;
 int rc=fwrite("BP01",1,4,f)!=4||write32(f,s->count);
 for(unsigned i=0;i<s->count&&!rc;i++){
  const BpEntry *e=&s->items[i];
  size_t k=strlen(e->key),v=e->kind==BP_STRING?strlen(e->text):0;
  rc=write32(f,e->kind)||write32(f,(uint32_t)k)||write32(f,e->bits)||write32(f,(uint32_t)v)||
     fwrite(e->key,1,k,f)!=k||fwrite(e->text,1,v,f)!=v;
 }
 int saved=rc?(errno?errno:EIO):0;
 if(rc)rc=-4;
 if(!rc&&fflush(f)){rc=-5;saved=errno;}
 if(!rc&&fsync(fileno(f))){rc=-6;saved=errno;}
 if(fclose(f)&&!rc){rc=-7;saved=errno;}
 if(!rc&&rename(tmp,path)){rc=-8;saved=errno;}
 if(rc){remove(tmp);errno=saved?saved:EIO;}
 return rc;
}
