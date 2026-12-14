#ifndef BULLY_LIB_PATH_H
#define BULLY_LIB_PATH_H
#include <stddef.h>
/* 1 = translated, 0 = unrelated, -1 = malformed/too long. */
int bully_lib_path(const char *root,const char *guest_dir,const char *path,char *out,size_t cap);
#endif
