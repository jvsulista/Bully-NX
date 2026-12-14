/* Mediated writes to sealed guest modules. Keep text RX; use the runtime's
 * temporary writable alias and instruction-cache maintenance for copying.
 * Does not implement arbitrary direct guest stores or executable heap/JIT. */
#include "bully_mem_range.h"
#include "so_util.h"
#include "codespace.h"
#include "bionic.h"
#include "error.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static Mutex g_copy_lock;
static __thread so_module *t_owner;
static __thread uintptr_t t_start;
static __thread size_t t_size;
volatile int g_cs_armed=1; /* always check guest destinations, including unarmed RX */
static const Elf32_Phdr *range(so_module *m,uintptr_t p,size_t n,int pages){
 if(!m||m->state!=SO_SEALED)return NULL;
 uintptr_t b=(uintptr_t)m->load_virtbase;
 for(int i=0;i<m->phnum;i++){
  const Elf32_Phdr *s=&m->phdr[i];
  if(s->p_type!=PT_LOAD||!s->p_memsz||s->p_vaddr>UINTPTR_MAX-b)continue;
  uintptr_t start=b+s->p_vaddr;size_t len=s->p_memsz;
  if(pages&&bully_page_span(start,len,&start,&len))continue;
  if(bully_range_contains(start,len,p,n))return s;
 }
 return NULL;
}
int b_mprotect(void *addr,size_t len,int prot){
 uintptr_t p=(uintptr_t)addr;
 if((p&4095u)||!len||(prot&~7)){b_set_errno(L_EINVAL);return -1;}
 uintptr_t lo;size_t span;
 if(bully_page_span(p,len,&lo,&span)){b_set_errno(L_EINVAL);return -1;}
 so_module *m=so_find_module_by_addr(addr);
 /* A PT_LOAD can start partway into its first page. */
 if(!m)for(so_module *q=so_first();q;q=q->next)if(range(q,lo,span,1)){m=q;break;}
 const Elf32_Phdr *seg=range(m,lo,span,1);
 t_owner=NULL;t_size=0;
 if(!seg){b_set_errno(L_ENOSYS);return -1;}
 if(seg->p_flags&PF_X){
  if(prot==(L_PROT_READ|L_PROT_EXEC))return 0;
  if(prot==(L_PROT_READ|L_PROT_WRITE|L_PROT_EXEC)){
   /* Logical permission for subsequent mediated copies on this thread.
    * The guest RX mapping itself is never writable. */
   t_owner=m;t_start=lo;t_size=span;return 0;
  }
 }else if((seg->p_flags&PF_W)&&prot==(L_PROT_READ|L_PROT_WRITE))return 0;
 b_set_errno(L_EACCES);return -1;
}
int cs_write(void *dst,const void *src,size_t n,int c,int kind){
 if(!n)return 1;
 uintptr_t p=(uintptr_t)dst;
 so_module *m=so_find_module_by_addr(dst);
 if(!m)return 0;
 const Elf32_Phdr *seg=range(m,p,n,0);
 if(!seg)fatal_error("Guest copy crosses module segment or uses unsealed memory");
 if((seg->p_flags&PF_W)&&!(seg->p_flags&PF_X))return 0;
 if(!(seg->p_flags&PF_X)||m!=t_owner||!bully_range_contains(t_start,t_size,p,n))
  fatal_error("Guest copy into protected module memory");
 if(kind<0||kind>2||n>16u*1024u*1024u||(kind!=2&&!src))fatal_error("Unsupported guest code copy");
 void *buf=malloc(n);
 if(!buf)fatal_error("Cannot allocate guest code copy buffer");
 if(kind==2)memset(buf,c,n);else memcpy(buf,src,n);
 mutexLock(&g_copy_lock);
 int rc=so_patch_code(dst,buf,n);
 mutexUnlock(&g_copy_lock);
 free(buf);
 if(rc)fatal_error("Guest writable alias operation failed: %d",rc);
 return 1;
}
