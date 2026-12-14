#ifndef BULLY_PREFS_H
#define BULLY_PREFS_H
#include <stdint.h>
#define BP_MAX 128
#define BP_KEY 128
#define BP_TEXT 2048
typedef enum { BP_BOOL=1,BP_INT=2,BP_FLOAT=3,BP_STRING=4 } BpKind;
typedef struct {char key[BP_KEY];char text[BP_TEXT];uint32_t bits;uint8_t kind;} BpEntry;
typedef struct {unsigned count; BpEntry items[BP_MAX];} BpStore;
int bp_load(BpStore *s,const char *path);
int bp_save(const BpStore *s,const char *path);
int bp_put(BpStore *s,const char *key,BpKind kind,uint32_t bits,const char *text);
const BpEntry *bp_get(const BpStore *s,const char *key);
#endif
