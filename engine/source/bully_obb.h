#ifndef BULLY_OBB_H
#define BULLY_OBB_H
#include <stdint.h>
int bully_obb_verify_file(const char *path,uint64_t expected_size,uint32_t expected_crc);
#endif
