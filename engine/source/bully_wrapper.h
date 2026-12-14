#ifndef BULLY_WRAPPER_H
#define BULLY_WRAPPER_H
#include <stddef.h>
#include <stdint.h>
/* Exact known modified APK initializer: verifies the existing delegate.
 * Called only after full module CRC and structural ELF validation. */
int bully_wrapper_verify(const unsigned char *e,size_t n,uint32_t dyn_address,uint32_t dyn_count,uint32_t sec_address,uint32_t sec_count);
#endif
