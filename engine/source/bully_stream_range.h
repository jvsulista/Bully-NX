#ifndef BULLY_STREAM_RANGE_H
#define BULLY_STREAM_RANGE_H
#include <stdint.h>
/* Validate Java byte-array range without signed overflow. */
int bully_stream_range(int32_t size,int32_t offset,int32_t count);
#endif
