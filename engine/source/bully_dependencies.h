#ifndef BULLY_DEPENDENCIES_H
#define BULLY_DEPENDENCIES_H
#include <stddef.h>
#include <stdint.h>
#define BULLY_MAX_MODULES 16
/* Return a bitset of packaged DT_NEEDED entries. Unknown external libraries
 * are rejected unless explicitly included in the platform library list. */
int bully_read_dependencies(const unsigned char *elf,size_t len,
 const char *const *names,unsigned count,uint32_t *mask);
/* Topologically order native images; reject cycles and invalid indices.
 * startup_mask is the transitive dependency closure of the main library,
 * not a claim about constructor order or later Java/dlopen calls. */
int bully_dependency_order(const uint32_t *deps,unsigned count,unsigned root,
 unsigned *order,uint32_t *startup_mask);
#endif
