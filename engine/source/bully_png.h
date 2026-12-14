#ifndef BULLY_PNG_H
#define BULLY_PNG_H
#include <stdint.h>
#include <stddef.h>
typedef struct {uint32_t w,h;size_t bytes;unsigned char *rgba;} BullyPng;
int bully_png_decode(const unsigned char *input,size_t n,unsigned sample,BullyPng *out);
void bully_png_free(BullyPng *p);
#endif
