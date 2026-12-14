/* Limited ARM32 IPv4 DNS bridge for the observed curl alarm usage.
 * alarm is thread-scoped here, NOT general POSIX SIGALRM delivery.
 * No guest code, authorization or connection success is simulated. */
#include <switch.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "bully_alarm.h"
#include "bully_dns.h"
#include "bionic.h"
#include "imports.h"
#include "util.h"

static __thread uint64_t deadline;
static uint64_t now_ns(void){return armTicksToNs(armGetSystemTick());}
unsigned b_alarm(unsigned seconds){
  return bully_alarm_exchange(&deadline,now_ns(),seconds);
}

/* Android's addrinfo layout is distinct from the sockaddr layout in libnx.
 * IPv4 only, explicit errors for unsupported families and flags. */
typedef struct {
  uint16_t family,port;
  uint32_t address;
  unsigned char zero[8];
} GuestIPv4;
typedef struct GuestAddr {
  int flags,family,socktype,protocol;
  uint32_t length;
  char *canonname;
  GuestIPv4 *address;
  struct GuestAddr *next;
} GuestAddr;
_Static_assert(sizeof(GuestIPv4)==16,"Linux sockaddr_in");
_Static_assert(sizeof(GuestAddr)==32,"Android ARM32 addrinfo");
static void guest_free(GuestAddr *p){
  while(p){GuestAddr *next=p->next;free(p->canonname);free(p->address);free(p);p=next;}
}
static int guest_lookup(const char *node,const char *svc,const GuestAddr *hints,GuestAddr **out){
  if(!out)return EAI_FAIL;
  *out=NULL;
  struct addrinfo h={0},*native=NULL;
  h.ai_family=AF_INET;
  if(hints){
    if(hints->family!=0&&hints->family!=2)return EAI_FAMILY;
    if(hints->flags & ~0x40f)return EAI_BADFLAGS;
    if(hints->socktype!=0&&hints->socktype!=1&&hints->socktype!=2)return EAI_SOCKTYPE;
    h.ai_flags=hints->flags;
    h.ai_socktype=hints->socktype==1?SOCK_STREAM:hints->socktype==2?SOCK_DGRAM:0;
    h.ai_protocol=hints->protocol;
  }
  uint32_t timeout=bully_alarm_dns_budget(deadline,now_ns(),15000u);
  if(!timeout)return EAI_AGAIN;
  int rc=bully_dns_lookup(node,svc,&h,&native,timeout);
  if(rc){if(native)freeaddrinfo(native);if(rc==EAI_SYSTEM)b_fix_errno();return rc;}
  GuestAddr **tail=out;
  for(struct addrinfo *p=native;p;p=p->ai_next){
    if(p->ai_family!=AF_INET||!p->ai_addr||p->ai_addrlen<sizeof(struct sockaddr_in))continue;
    const struct sockaddr_in *in=(const struct sockaddr_in*)p->ai_addr;
    GuestAddr *g=calloc(1,sizeof *g);
    if(!g){rc=EAI_MEMORY;break;}
    g->address=calloc(1,sizeof *g->address);
    if(!g->address){free(g);rc=EAI_MEMORY;break;}
    if(p->ai_canonname){
      g->canonname=strdup(p->ai_canonname);
      if(!g->canonname){guest_free(g);rc=EAI_MEMORY;break;}
    }
    g->flags=p->ai_flags;g->family=2;
    g->socktype=p->ai_socktype==SOCK_STREAM?1:p->ai_socktype==SOCK_DGRAM?2:0;
    g->protocol=p->ai_protocol;g->length=sizeof(GuestIPv4);
    g->address->family=2;g->address->port=in->sin_port;
    g->address->address=in->sin_addr.s_addr;
    *tail=g;tail=&g->next;
  }
  if(native)freeaddrinfo(native);
  if(rc||!*out){guest_free(*out);*out=NULL;return rc?rc:EAI_NONAME;}
  return 0;
}
static int guest_getaddrinfo(const char *node,const char *svc,const void *hints,void **out){
  if(!out)return EAI_FAIL;
  GuestAddr *result=NULL;
  int rc=guest_lookup(node,svc,hints,&result);
  *out=result;
  return rc;
}
static void guest_freeaddrinfo(void *p){guest_free(p);}

/* Thread-local hostent storage valid until the next lookup on this thread. */
static __thread struct hostent host;
static __thread char host_name[256];
static __thread uint32_t host_ip[32];
static __thread char *host_addresses[33];
static __thread char *host_aliases[1];
int *b___get_h_errno(void);
static void *guest_gethostbyname(const char *name){
  if(!name||strlen(name)>=sizeof host_name){*b___get_h_errno()=HOST_NOT_FOUND;return NULL;}
  GuestAddr hints={.family=2,.socktype=1},*list=NULL;
  int rc=guest_lookup(name,NULL,&hints,&list);
  if(rc){*b___get_h_errno()=rc==EAI_AGAIN?TRY_AGAIN:HOST_NOT_FOUND;return NULL;}
  unsigned n=0;
  for(GuestAddr *p=list;p&&n<32;p=p->next){
    host_ip[n]=p->address->address;host_addresses[n]=(char*)&host_ip[n];n++;
  }
  guest_free(list);
  if(!n){*b___get_h_errno()=NO_DATA;return NULL;}
  memcpy(host_name,name,strlen(name)+1);
  host_addresses[n]=NULL;host_aliases[0]=NULL;
  host.h_name=host_name;host.h_aliases=host_aliases;host.h_addrtype=2;
  host.h_length=4;host.h_addr_list=host_addresses;
  *b___get_h_errno()=0;return &host;
}
const DynLibFunction port_imports[]={
  {"getaddrinfo",(uintptr_t)guest_getaddrinfo},
  {"freeaddrinfo",(uintptr_t)guest_freeaddrinfo},
  {"gethostbyname",(uintptr_t)guest_gethostbyname}
};
const int port_imports_count=sizeof(port_imports)/sizeof(port_imports[0]);
