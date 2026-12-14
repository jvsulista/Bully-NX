#ifndef BULLY_PATH_RULES_H
#define BULLY_PATH_RULES_H
#include <stddef.h>
/* Allow only paths with no parent traversal, device prefix or backslashes.
 * This is a lexical check; storage must be the Switch FAT/exFAT mount. */
int bully_java_path_ok(const char *path);
int bully_path_join(char *out,size_t cap,const char *parent,const char *child);
int bully_path_under(const char *root,const char *path);
#endif
