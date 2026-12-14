#ifndef BULLY_HTTP_PARSE_H
#define BULLY_HTTP_PARSE_H
#include <stddef.h>
#define BHP_HEADER_MAX 16384
typedef struct {int status,chunked,has_length;size_t length,body_offset;char reason[256],headers[BHP_HEADER_MAX];} BullyHttpResponse;
/* 0: need more bytes, 1: complete headers, -1: malformed/unsupported. */
int bully_http_parse(const unsigned char *data,size_t n,BullyHttpResponse *r);
/* 0: incomplete, 1: complete, -1: invalid. Compacts only after validating all chunks. */
int bully_http_dechunk(unsigned char *data,size_t n,size_t *out);
#endif
