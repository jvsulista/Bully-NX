#ifndef BULLY_MANIFEST_H
#define BULLY_MANIFEST_H
#include <stddef.h>
#include <stdint.h>
typedef struct {char package[128],version[96];uint32_t code;} BullyManifest;
int bully_manifest_parse(const void *data,size_t len,BullyManifest *out);
#endif
