#ifndef BULLY_DNS_H
#define BULLY_DNS_H
#include <stdint.h>
struct addrinfo;
/* Host-native addrinfo, NOT an Android ABI structure. Call freeaddrinfo
 * on success. Uses the system DNS resolver, never an invented answer. */
int bully_dns_lookup(const char *node,const char *service,
                     const struct addrinfo *hints,struct addrinfo **out,
                     uint32_t timeout_ms);
#endif
