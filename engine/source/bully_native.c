/* Native log assertion and Bionic stdio data symbols.
 * Android assertions are fatal, never reported as success. */
#include <stdlib.h>
#include <stdarg.h>
#include <stdio.h>
#include "bionic.h"
#include "util.h"
void *b_bully_stdin=&b___sF[0];
void *b_bully_stderr=&b___sF[2*B_FILE_SIZE];
void b___android_log_assert(const char *cond,const char *tag,const char *fmt,...) {
  char msg[1024];
  va_list ap;
  va_start(ap,fmt);
  if(fmt) vsnprintf(msg,sizeof msg,fmt,ap);
  else snprintf(msg,sizeof msg,"assertion failed: %s",cond?cond:"(null)");
  va_end(ap);
  debugPrintf("[fatal/%s] %s\n",tag?tag:"Bully",msg);
  abort();
}
