#include "bully_prefs.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
static BpStore s,t;
int main(int argc,char **argv){
 assert(argc==2);remove(argv[1]);
 assert(!bp_load(&s,argv[1])&&s.count==0);
 assert(!bp_put(&s,"music",BP_BOOL,1,NULL));
 assert(!bp_put(&s,"volume",BP_FLOAT,0x3f000000u,NULL));
 assert(!bp_put(&s,"slot",BP_INT,7,NULL));
 assert(!bp_put(&s,"name",BP_STRING,0,"Player"));
 assert(bp_put(&s,"bad",BP_BOOL,2,NULL));
 assert(!bp_save(&s,argv[1]));
 assert(!bp_load(&t,argv[1])&&t.count==4);
 assert(bp_get(&t,"music")->bits==1);
 assert(bp_get(&t,"volume")->bits==0x3f000000u);
 assert(bp_get(&t,"slot")->bits==7);
 assert(!strcmp(bp_get(&t,"name")->text,"Player"));
 assert(!bp_put(&s,"slot",BP_INT,8,NULL)&&!bp_save(&s,argv[1]));
 assert(!bp_load(&t,argv[1])&&bp_get(&t,"slot")->bits==8);
 FILE *f=fopen(argv[1],"ab");assert(f);fputc(1,f);fclose(f);
 assert(bp_load(&t,argv[1])&&bp_get(&t,"slot")->bits==8);
 remove(argv[1]);
 /* Android preference directory may not exist on the first boot. */
 char dir[1024],nested[1024],file[1024];
 assert(snprintf(dir,sizeof dir,"%s.dir",argv[1])<(int)sizeof dir);
 assert(snprintf(nested,sizeof nested,"%s/shared_prefs",dir)<(int)sizeof nested);
 assert(snprintf(file,sizeof file,"%s/prefs.bnx",nested)<(int)sizeof file);
 remove(file);rmdir(nested);rmdir(dir);
 assert(!bp_save(&s,file));
 assert(!bp_load(&t,file)&&bp_get(&t,"slot")->bits==8);
 assert(!remove(file)&&!rmdir(nested)&&!rmdir(dir));
 /* A file in place of a directory must fail, not be overwritten. */
 FILE *blocked=fopen(dir,"wb");assert(blocked);assert(!fclose(blocked));
 assert(bp_save(&s,file)&&errno==ENOTDIR);
 assert(!remove(dir));
 puts("Preference persistence, missing directories and corrupt-file rejection passed");return 0;
}
