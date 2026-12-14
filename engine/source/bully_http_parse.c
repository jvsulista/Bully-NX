#include "bully_http_parse.h"
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <ctype.h>
#include <stdio.h>
static size_t line_end(const unsigned char *p,size_t n,size_t at){
 for(size_t i=at;i+1<n;i++)if(p[i]=='\r'&&p[i+1]=='\n')return i;
 return SIZE_MAX;
}
int bully_http_parse(const unsigned char *p,size_t n,BullyHttpResponse *r){
 if(!p||!r)return -1;
 size_t e=line_end(p,n,0);if(e==SIZE_MAX)return n>=BHP_HEADER_MAX?-1:0;
 if(e<12||e>=sizeof r->reason+13||memcmp(p,"HTTP/1.",7)||!isdigit(p[7])||p[8]!=' '||!isdigit(p[9])||!isdigit(p[10])||!isdigit(p[11])||(e>12&&p[12]!=' '))return -1;
 memset(r,0,sizeof *r);r->status=(p[9]-'0')*100+(p[10]-'0')*10+p[11]-'0';
 if(r->status<200||r->status>599)return -1;
 size_t reason=e>13?e-13:0;if(reason>=sizeof r->reason)return -1;
 memcpy(r->reason,p+13,reason);
 size_t at=e+2,used=0;
 while(at<n){
  e=line_end(p,n,at);if(e==SIZE_MAX)return n>=BHP_HEADER_MAX?-1:0;
  if(e+2>BHP_HEADER_MAX)return -1;
  if(e==at){r->body_offset=e+2;return r->chunked&&r->has_length?-1:1;}
  size_t colon=at;while(colon<e&&p[colon]!=':')colon++;
  if(colon==at||colon==e)return -1;
  for(size_t i=at;i<colon;i++)if(!isalnum(p[i])&&!strchr("!#$%&'*+-.^_`|~",p[i]))return -1;
  size_t s=colon+1;while(s<e&&(p[s]==' '||p[s]=='\t'))s++;
  size_t t=e;while(t>s&&(p[t-1]==' '||p[t-1]=='\t'))t--;
  for(size_t i=s;i<t;i++)if(p[i]<32&&p[i]!='\t')return -1;
  size_t name=colon-at,len=t-s;
  if(name==14&&!strncasecmp((const char*)p+at,"Content-Length",14)){
   size_t v=0;if(!len)return -1;
   for(size_t i=s;i<t;i++){if(!isdigit(p[i])||v>(SIZE_MAX-(p[i]-'0'))/10)return -1;v=v*10+p[i]-'0';}
   if(r->has_length&&r->length!=v)return -1;
   r->has_length=1;r->length=v;
  }
  if(name==17&&!strncasecmp((const char*)p+at,"Transfer-Encoding",17)){
   if(len!=7||strncasecmp((const char*)p+s,"chunked",7))return -1;
   r->chunked=1;
  }
  if(used+name+len+3>=sizeof r->headers)return -1;
  memcpy(r->headers+used,p+at,name);used+=name;r->headers[used++]=':';
  memcpy(r->headers+used,p+s,len);used+=len;r->headers[used++]='\n';r->headers[used]=0;
  at=e+2;
 }
 return n>=BHP_HEADER_MAX?-1:0;
}
static int chunk_pass(unsigned char *p,size_t n,size_t *out,int compact){
 size_t at=0,dst=0;
 for(;;){
  size_t e=line_end(p,n,at);if(e==SIZE_MAX)return 0;
  if(e-at>128)return -1;
  size_t val=0,i=at,digits=0;
  while(i<e&&p[i]!=';'){
   unsigned char c=p[i++];unsigned v;
   if(c>='0'&&c<='9')v=c-'0';else if(c>='a'&&c<='f')v=c-'a'+10;else if(c>='A'&&c<='F')v=c-'A'+10;else return -1;
   if(val>(SIZE_MAX-v)/16)return -1;
   val=val*16+v;digits++;
  }
  if(!digits)return -1;
  at=e+2;
  if(!val){
   for(;;){e=line_end(p,n,at);if(e==SIZE_MAX)return 0;if(e==at){*out=dst;return 1;}at=e+2;}
  }
  if(val>n-at||n-at-val<2)return 0;
  if(p[at+val]!='\r'||p[at+val+1]!='\n')return -1;
  if(compact)memmove(p+dst,p+at,val);
  dst+=val;at+=val+2;
 }
}
int bully_http_dechunk(unsigned char *p,size_t n,size_t *out){
 if(!p||!out)return -1;
 int rc=chunk_pass(p,n,out,0);return rc==1?chunk_pass(p,n,out,1):rc;
}
