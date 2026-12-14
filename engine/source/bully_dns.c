/* Native resolver cancellation bring-up. Not a POSIX alarm implementation.
 * No guest calls are routed here until sockaddr/addrinfo translation and
 * libcurl timeout behavior have been verified. */
#include "bully_dns.h"
#include "bully_deadline.h"
#include <switch.h>
#include <switch/runtime/resolver.h>
#include <netdb.h>
#include <stdlib.h>
#include "util.h"

typedef struct {
  uint64_t deadline;
  u32 handle;
  unsigned finished,expired;
} DnsTimer;
static uint64_t now_ns(void) {
  return armTicksToNs(armGetSystemTick());
}
static void cancel_on_deadline(void *arg) {
  DnsTimer *t=arg;
  while(!__atomic_load_n(&t->finished,__ATOMIC_ACQUIRE)) {
    uint64_t left=bully_deadline_remaining(now_ns(),t->deadline);
    if(!left) {
      __atomic_store_n(&t->expired,1,__ATOMIC_RELEASE);
      Result rc=resolverCancel(t->handle);
      if(R_FAILED(rc)) debugPrintf("[dns] cancel failed: 0x%x\n",(unsigned)rc);
      /* Retry until the caller returns: the first cancel may race with the
       * start of the IPC call. The handle is not reused before thread join. */
      svcSleepThread(10000000ll);
    } else {
      svcSleepThread((s64)(left<10000000ull?left:10000000ull));
    }
  }
}
int bully_dns_lookup(const char *node,const char *service,
                     const struct addrinfo *hints,struct addrinfo **out,
                     uint32_t timeout_ms) {
  if(!out) return EAI_FAIL;
  *out=NULL;
  if(!timeout_ms || (!node&&!service))return EAI_FAIL;
  DnsTimer timer={0};
  timer.handle=resolverGetCancelHandle();
  if(!timer.handle)return EAI_AGAIN;
  timer.deadline=bully_deadline_after(now_ns(),timeout_ms);
  Thread thread;
  if(R_FAILED(threadCreate(&thread,cancel_on_deadline,&timer,NULL,0x8000,0x2c,-2)))
    return EAI_AGAIN;
  if(R_FAILED(threadStart(&thread))) {
    threadClose(&thread);
    return EAI_AGAIN;
  }
  int rc=getaddrinfo(node,service,hints,out);
  unsigned expired=__atomic_load_n(&timer.expired,__ATOMIC_ACQUIRE) ||
      !bully_deadline_remaining(now_ns(),timer.deadline);
  __atomic_store_n(&timer.finished,1,__ATOMIC_RELEASE);
  /* Do not return with a worker holding a pointer to the stack. */
  if(R_FAILED(threadWaitForExit(&thread))) abort();
  threadClose(&thread);
  if(expired){
    if(*out){freeaddrinfo(*out);*out=NULL;}
    return EAI_AGAIN;
  }
  return rc;
}
