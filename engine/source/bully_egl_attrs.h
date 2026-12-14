#ifndef BULLY_EGL_ATTRS_H
#define BULLY_EGL_ATTRS_H
#include <stddef.h>
#include <stdint.h>
/* Attribute lists contain key/value pairs and EGL_NONE (0x3038). */
int bully_egl_attrs_valid(const int32_t *a,size_t n);
#endif
