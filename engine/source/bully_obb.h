#ifndef BULLY_OBB_H
#define BULLY_OBB_H
#include <stdint.h>
typedef void (*BullyObbProgress)(uint64_t done,uint64_t total,void *ctx);
typedef struct {uint64_t bytes;uint32_t crc;int system_error;} BullyObbResult;
int bully_obb_verify_progress(const char *path,uint64_t expected_size,uint32_t expected_crc,BullyObbProgress progress,void *ctx,BullyObbResult *result);
int bully_obb_verify_file(const char *path,uint64_t expected_size,uint32_t expected_crc);
#endif
