/* Actual asynchronous HTTPS on the pinned ARM32 libnx SSL service.
 * Never fabricate a server response, disable verification, redirect credentials
 * or bypass an entitlement. JNI calls happen only on the HAL owner thread. */
#include "bully_hal_http.h"
#include "bully_http_parse.h"
#include "util.h"
#include <switch.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netdb.h>
#include <poll.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#define HTTP "com/rockstargames/hal/andHttp"
#define MAX_PENDING 8
#define MAX_BODY (2u*1024u*1024u)
typedef struct {
 jint id;int head,cancelled,done,error;
 char url[2048],headers[8192];
 BullyHttpResponse response;
 unsigned char *data;size_t size;
} Request;
static Mutex lock;
static Thread worker;
static int started,stop,net_ready,ssl_ready;
static Request *queue[MAX_PENDING],*active;
static unsigned count;
static uintptr_t on_error,on_response,on_data,on_finish;
static JObj *owner;
int bully_jni_exception_pending(void);
static uintptr_t checked(so_module *g,const char *name,uintptr_t expected){
 uintptr_t a=so_try_find_addr_rx(g,name),b=(uintptr_t)g->load_virtbase,p=a&~(uintptr_t)1;
 if(a!=b+expected||p<b||so_find_module_by_addr((void*)p)!=g)return 0;
 uint64_t off=p-b;
 for(int i=0;i<g->phnum;i++){
  const Elf32_Phdr *s=&g->phdr[i];
  if(s->p_type==PT_LOAD&&(s->p_flags&PF_X)&&off>=s->p_vaddr&&off+2<=(uint64_t)s->p_vaddr+s->p_memsz)return a;
 }
 return 0;
}
static int url_parts(const char *url,char *host,size_t cap,char *path,size_t pathcap){
 if(strncmp(url,"https://",8))return -1; /* no plaintext credentials */
 const char *s=url+8,*e=s;while(*e&&*e!='/'&&*e!='?'&&*e!='#')e++;
 size_t n=(size_t)(e-s);if(!n||n>=cap)return -1;
 for(size_t i=0;i<n;i++)if(!isalnum((unsigned char)s[i])&&s[i]!='.'&&s[i]!='-')return -1;
 memcpy(host,s,n);host[n]=0;
 if(*e=='#'||strchr(e,'#'))return -1;
 for(const char *p=e;*p;p++)if((unsigned char)*p<=32||(unsigned char)*p>=127)return -1;
 int l=snprintf(path,pathcap,"%s%s",*e=='/'?"":"/",e);
 return l<0||(size_t)l>=pathcap?-1:0;
}
static int headers_append(char *out,size_t cap,size_t *used,const char *src){
 /* Original Java GET tokenizes name:value\n. Reject malformed lines and
  * framing/connection overrides; preserve all other original headers. */
 while(*src){
  const char *end=strchr(src,'\n');if(!end)end=src+strlen(src);
  const char *colon=memchr(src,':',(size_t)(end-src));
  if(!colon||colon==src)return -1;
  const char *v=colon+1;while(v<end&&(*v==' '||*v=='\t'))v++;
  const char *t=end;if(t>v&&t[-1]=='\r')t--;
  size_t name=(size_t)(colon-src),len=(size_t)(t-v);
  for(const char *p=src;p<colon;p++)if(!isalnum((unsigned char)*p)&&*p!='-')return -1;
  for(const char *p=v;p<t;p++)if((unsigned char)*p<32||(unsigned char)*p==127)return -1;
  int skip=(name==4&&!strncasecmp(src,"Host",4))||(name==10&&!strncasecmp(src,"Connection",10))||(name==14&&!strncasecmp(src,"Content-Length",14))||(name==17&&!strncasecmp(src,"Transfer-Encoding",17))||(name==15&&!strncasecmp(src,"Accept-Encoding",15));
  if(!skip){
   if(*used+name+len+4>=cap)return -1;
   memcpy(out+*used,src,name);*used+=name;memcpy(out+*used,": ",2);*used+=2;
   memcpy(out+*used,v,len);*used+=len;memcpy(out+*used,"\r\n",2);*used+=2;
  }
  src=*end?end+1:end;
 }
 return 0;
}
static int connect_host(const char *host){
 struct addrinfo hint={0},*list=NULL;hint.ai_family=AF_INET;hint.ai_socktype=SOCK_STREAM;
 if(getaddrinfo(host,"443",&hint,&list))return -1;
 int fd=-1,attempts=0;
 for(struct addrinfo *a=list;a&&attempts++<3;a=a->ai_next){
  fd=socket(a->ai_family,a->ai_socktype,a->ai_protocol);if(fd<0)continue;
  int flags=fcntl(fd,F_GETFL,0);
  if(flags<0||fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0){close(fd);fd=-1;continue;}
  int rc=connect(fd,a->ai_addr,a->ai_addrlen);
  if(rc<0&&errno==EINPROGRESS){
   struct pollfd p={fd,POLLOUT,0};int err=0;socklen_t n=sizeof err;
   rc=poll(&p,1,6000)>0&&getsockopt(fd,SOL_SOCKET,SO_ERROR,&err,&n)==0&&!err?0:-1;
  }
  if(!rc&&fcntl(fd,F_SETFL,flags)==0)break;
  close(fd);fd=-1;
 }
 freeaddrinfo(list);return fd;
}
static int request(Request *r){
 char host[256],path[2048],tx[12288];
 if(url_parts(r->url,host,sizeof host,path,sizeof path))return -10;
 if(!hosversionAtLeast(16,0,0))return -11; /* bounded TLS timeout required */
 if(!net_ready){Result rc=socketInitializeDefault();if(R_FAILED(rc))return -12;net_ready=1;}
 if(!ssl_ready){Result rc=sslInitialize(1);if(R_FAILED(rc))return -13;ssl_ready=1;}
 int h=snprintf(tx,sizeof tx,"%s %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\nAccept-Encoding: identity\r\n",r->head?"HEAD":"GET",path,host);
 if(h<0||(size_t)h>=sizeof tx)return -10;
 size_t used=(size_t)h;if(headers_append(tx,sizeof tx,&used,r->headers)||used+2>=sizeof tx)return -10;
 memcpy(tx+used,"\r\n",2);used+=2;
 int fd=connect_host(host);if(fd<0)return -14;
 SslContext ctx={0};SslConnection conn={0};int have_ctx=0,have_conn=0,err=-15;
 Result rc=sslCreateContext(&ctx,SslVersion_TlsV12);if(R_FAILED(rc))goto end;
 have_ctx=1;rc=sslContextCreateConnection(&ctx,&conn);if(R_FAILED(rc))goto end;
 have_conn=1;
 if(R_FAILED(sslConnectionSetOption(&conn,SslOptionType_DoNotCloseSocket,true))||
    R_FAILED(sslConnectionSetHostName(&conn,host,(u32)strlen(host)+1))||
    R_FAILED(sslConnectionSetVerifyOption(&conn,SslVerifyOption_PeerCa|SslVerifyOption_HostName|SslVerifyOption_DateCheck))||
    R_FAILED(sslConnectionSetIoMode(&conn,SslIoMode_Blocking))||
    R_FAILED(sslConnectionSetIoTimeout(&conn,8000)))goto end;
 errno=0;int mapped=socketSslConnectionSetSocketDescriptor(&conn,fd);
 if(mapped>=0)close(mapped);else if(errno!=ENOENT)goto end;
 if(R_FAILED(sslConnectionDoHandshake(&conn,NULL,NULL,NULL,0))){err=-16;goto end;}
 err=-17;
 for(size_t pos=0;pos<used;){u32 n=0;if(R_FAILED(sslConnectionWrite(&conn,tx+pos,(u32)(used-pos),&n))||!n)goto end;pos+=n;}
 size_t cap=16384,got=0;unsigned char *buf=malloc(cap);
 if(!buf){err=-18;goto end;}
 int parsed=0,complete=0;err=-19;
 while(got<MAX_BODY+BHP_HEADER_MAX){
  if(got==cap){
   size_t next=cap*2;if(next>MAX_BODY+BHP_HEADER_MAX)next=MAX_BODY+BHP_HEADER_MAX;
   unsigned char *tmp=realloc(buf,next);if(!tmp){err=-18;break;}buf=tmp;cap=next;
  }
  u32 n=0;rc=sslConnectionRead(&conn,buf+got,(u32)(cap-got),&n);
  if(R_FAILED(rc))break;
  got+=n;
  if(!parsed){
   int p=bully_http_parse(buf,got,&r->response);if(p<0)break;
   if(p==1)parsed=1;
  }
  if(parsed){
   size_t off=r->response.body_offset,body=got-off;
   if(r->head||r->response.status==204||r->response.status==304){r->size=0;complete=1;break;}
   if(r->response.chunked){size_t decoded=0;int p=bully_http_dechunk(buf+off,body,&decoded);if(p<0)break;if(p==1){r->size=decoded;complete=1;break;}}
   else if(r->response.has_length){
    if(r->response.length>MAX_BODY)break;
    if(body>=r->response.length){r->size=r->response.length;complete=1;break;}
   }else if(!n){r->size=body;complete=body<=MAX_BODY;break;}
  }
  if(!n)break;
 }
 if(complete&&r->size<=MAX_BODY){memmove(buf,buf+r->response.body_offset,r->size);r->data=buf;err=0;}else free(buf);
 end:
 if(have_conn)sslConnectionClose(&conn);
 if(have_ctx)sslContextClose(&ctx);
 close(fd);return err;
}
static void run_worker(void *arg){
 (void)arg;
 for(;;){
  mutexLock(&lock);
  if(stop){mutexUnlock(&lock);break;}
  Request *r=NULL;if(!active)for(unsigned i=0;i<count;i++)if(!queue[i]->done){active=r=queue[i];break;}
  mutexUnlock(&lock);
  if(!r){svcSleepThread(10000000ll);continue;}
  int error=request(r);
  mutexLock(&lock);r->error=error;r->done=1;active=NULL;mutexUnlock(&lock);
 }
 if(ssl_ready)sslExit();
 if(net_ready)socketExit();
}
int bully_hal_http_prepare(so_module *game){
 if(!game||game->state!=SO_SEALED||!game->inited||on_error)return -1;
 on_error=checked(game,"Java_com_rockstargames_hal_andHttp_onError",0x3457dd);
 on_response=checked(game,"Java_com_rockstargames_hal_andHttp_onReceivedResponse",0x345831);
 on_data=checked(game,"Java_com_rockstargames_hal_andHttp_onReceivedData",0x345789);
 on_finish=checked(game,"Java_com_rockstargames_hal_andHttp_onConnectionFinished",0x345809);
 if(!on_error||!on_response||!on_data||!on_finish)return -2;
 owner=jni_new(HTTP);return owner?0:-3;
}
static void release(Request *r){if(r){free(r->data);free(r);}}
jvalue bully_j_hal_http(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;
 if(!owner||!a){jni_throw("java/lang/IllegalStateException","HTTP adapter unavailable");return jv_none();}
 jint id=a[0].i;mutexLock(&lock);
 unsigned i=0;while(i<count&&queue[i]->id!=id)i++;
 if(!strcmp(m->name,"cancelConnection")){
  if(i<count)queue[i]->cancelled=1;
  mutexUnlock(&lock);return jv_none();
 }
 if(i<count||count==MAX_PENDING){mutexUnlock(&lock);jni_throw("java/lang/IllegalStateException","HTTP queue full or duplicate");return jv_none();}
 Request *r=calloc(1,sizeof *r);
 if(!r){mutexUnlock(&lock);jni_throw("java/lang/OutOfMemoryError","HTTP request");return jv_none();}
 r->id=id;r->head=!strcmp(m->name,"HEAD");
 const char *url=a[1].l?jni_utf(a[1].l):"";
 const char *hdr=!r->head&&a[2].l?jni_utf(a[2].l):"";
 if((strcmp(m->name,"GET")&&strcmp(m->name,"HEAD"))||!url||!hdr||strlen(url)>=sizeof r->url||strlen(hdr)>=sizeof r->headers){r->done=1;r->error=-10;}
 else{strcpy(r->url,url);strcpy(r->headers,hdr);}
 if(!started&&!r->done){
  Result rc=threadCreate(&worker,run_worker,NULL,NULL,0x10000,0x2c,-2);
  if(R_SUCCEEDED(rc)){rc=threadStart(&worker);if(R_SUCCEEDED(rc))started=1;else threadClose(&worker);}
  if(!started){r->done=1;r->error=-20;}
 }
 queue[count++]=r;mutexUnlock(&lock);
 debugPrintf("[hal-http] original %s request %d queued for verified HTTPS\n",m->name,id);log_flush_ring();return jv_none();
}
int bully_hal_http_poll(void){
 if(!owner)return -1;
 for(int n=0;n<4;n++){
  mutexLock(&lock);unsigned i=0;while(i<count&&(!queue[i]->done||queue[i]==active))i++;
  if(i==count){mutexUnlock(&lock);break;}
  Request *r=queue[i];memmove(queue+i,queue+i+1,(--count-i)*sizeof queue[0]);mutexUnlock(&lock);
  if(r->cancelled){release(r);continue;}
  jint id=r->id;jni_set_field(owner,"id",jv_i(id),0);
  if(!r->error){
   JObj *reason=jni_str(r->response.reason),*headers=jni_str(r->response.headers),*data=jni_array('B',(int)r->size);
   if(!reason||!headers||!data||(r->size&&!data->a.data)){r->error=-18;}
   else{
    if(r->size)memcpy(data->a.data,r->data,r->size);
    debugPrintf("[hal-http] real verified TLS response id=%d status=%d bytes=%u\n",id,r->response.status,(unsigned)r->size);log_flush_ring();
    ((void(*)(void*,JObj*,jint,jint,JObj*,JObj*))on_response)(g_jni_env,owner,id,r->response.status,reason,headers);
    if(!bully_jni_exception_pending())((void(*)(void*,JObj*,jint,JObj*,jint))on_data)(g_jni_env,owner,id,data,(jint)r->size);
    if(!bully_jni_exception_pending())((void(*)(void*,JObj*,jint))on_finish)(g_jni_env,owner,id);
   }
   jni_release(reason);jni_release(headers);jni_release(data);
  }
  if(r->error&&!bully_jni_exception_pending()){
   debugPrintf("[hal-http] request %d real transport error stage=%d; original onError(-1)\n",id,r->error);log_flush_ring();
   ((void(*)(void*,JObj*,jint,jint))on_error)(g_jni_env,owner,id,-1);
  }
  release(r);
  if(bully_jni_exception_pending()){jni_exception_report("andHttp original completion");log_flush_ring();return -2;}
 }
 return 0;
}
void bully_hal_http_stop(void){
 if(!started)return;
 mutexLock(&lock);stop=1;mutexUnlock(&lock);
 threadWaitForExit(&worker);threadClose(&worker);started=0;
 for(unsigned i=0;i<count;i++)release(queue[i]);
 count=0;
}
