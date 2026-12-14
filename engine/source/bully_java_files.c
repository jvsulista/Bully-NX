/* Real Java File objects for native JNI calls. No arbitrary host paths,
 * authentication changes or fabricated file existence. */
#include "bully_java_files.h"
#include "bully_path_rules.h"
#include "dcr_path.h"
#include "dcr_setup.h"
#include <dirent.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

static void release_path(JObj *o){free(o->p);o->p=NULL;}
static int set_path(JObj *o,const char *p){
 if(!o||!bully_java_path_ok(p)){jni_throw("java/lang/IllegalArgumentException","unsupported file path");return 0;}
 size_t len=strlen(p);
 char *copy=malloc(len+1);
 if(!copy){jni_throw("java/lang/OutOfMemoryError","File path");return 0;}
 memcpy(copy,p,len+1);
 while(len>1&&copy[len-1]=='/')copy[--len]=0;
 if(o->p&&o->finalize)o->finalize(o);
 o->p=copy;o->finalize=release_path;return 1;
}
static JObj *make_file(const char *p){
 JObj *o=jni_new("java/io/File");
 if(!o)return NULL;
 if(!set_path(o,p)){jni_release(o);return NULL;}
 return o;
}
static const char *path_of(JObj *o){
 return o&&jni_is(o,"java/io/File")?(const char*)o->p:NULL;
}
static const char *translate_file(JObj *o,char *buf,size_t cap){
 const char *path=path_of(o);
 if(!bully_java_path_ok(path))return NULL;
 const char *real=dcr_translate_path(path,buf,cap);
 return bully_path_under(dcr_game_root(),real)?real:NULL;
}
jvalue bully_j_file_ctor(JObj *o,const jvalue *a,const JMethod *m){
 if(!a){jni_throw("java/lang/NullPointerException","File path");return jv_none();}
 if(!strcmp(m->sig,"(Ljava/lang/String;)V")){
  if(!a[0].l){jni_throw("java/lang/NullPointerException","File path");return jv_none();}
  set_path(o,jni_utf(a[0].l));return jv_none();
 }
 if(!a[1].l){jni_throw("java/lang/NullPointerException","File child");return jv_none();}
 const char *parent="";
 if(a[0].l)parent=!strcmp(m->sig,"(Ljava/io/File;Ljava/lang/String;)V")?path_of(a[0].l):jni_utf(a[0].l);
 char path[512];
 if(bully_path_join(path,sizeof path,parent,jni_utf(a[1].l))){jni_throw("java/lang/IllegalArgumentException","File path");return jv_none();}
 set_path(o,path);return jv_none();
}
jvalue bully_j_file_name(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;(void)m;const char *p=path_of(o);if(!p)return jv_l(NULL);
 const char *last=strrchr(p,'/');return jv_l(jni_str(last?last+1:p));
}
jvalue bully_j_file_parent(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;(void)m;const char *p=path_of(o);
 if(!p||!strcmp(p,"/"))return jv_l(NULL);
 const char *last=strrchr(p,'/');
 if(!last)return jv_l(NULL);
 char parent[512];size_t n=last==p?1:(size_t)(last-p);
 if(n>=sizeof parent)return jv_l(NULL);
 memcpy(parent,p,n);parent[n]=0;return jv_l(make_file(parent));
}
jvalue bully_j_file_absolute(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;const char *p=path_of(o);char full[768];
 if(!p)return jv_l(NULL);
 if(*p!='/'){
  if(bully_path_join(full,sizeof full,dcr_cwd(),p))return jv_l(NULL);
  p=full;
 }
 return jv_l(!strcmp(m->sig,"()Ljava/io/File;")?make_file(p):jni_str(p));
}
jvalue bully_j_file_mkdir(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;char buf[DCR_PATH_MAX];const char *real=translate_file(o,buf,sizeof buf);
 if(!real)return jv_z(0);
 struct stat st;if(!stat(real,&st))return jv_z(0);
 if(!strcmp(m->name,"mkdir"))return jv_z(mkdir(real,0777)==0);
 rt_mkdirs(real);return jv_z(!stat(real,&st)&&S_ISDIR(st.st_mode));
}
#define LIST_LIMIT 4096
jvalue bully_j_file_list(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;char realbuf[DCR_PATH_MAX];const char *real=translate_file(o,realbuf,sizeof realbuf);
 if(!real)return jv_l(NULL);
 DIR *dir=opendir(real);if(!dir)return jv_l(NULL);
 JObj **values=calloc(LIST_LIMIT,sizeof *values);if(!values){closedir(dir);jni_throw("java/lang/OutOfMemoryError","File list");return jv_l(NULL);}
 unsigned n=0;int failed=0;struct dirent *ent;
 int as_file=!strcmp(m->sig,"()[Ljava/io/File;");
 for(;;){
  errno=0;ent=readdir(dir);if(!ent){if(errno)failed=1;break;}
  if(!strcmp(ent->d_name,".")||!strcmp(ent->d_name,".."))continue;
  if(n==LIST_LIMIT){failed=1;break;}
  if(as_file){char p[512];if(bully_path_join(p,sizeof p,path_of(o),ent->d_name)){failed=1;break;}values[n]=make_file(p);}
  else values[n]=jni_str(ent->d_name);
  if(!values[n]){failed=1;break;}
  n++;
 }
 closedir(dir);
 JObj *array=NULL;
 if(!failed){
  array=jni_array('L',(jsize)n);
  if(array&&array->a.data){
   array->cls=jni_class(as_file?"[Ljava/io/File;":"[Ljava/lang/String;");
   for(unsigned i=0;i<n;i++){((JObj**)array->a.data)[i]=values[i];values[i]=NULL;}
  }else{jni_release(array);array=NULL;}
 }
 for(unsigned i=0;i<n;i++)jni_release(values[i]);
 free(values);
 return jv_l(array);
}
