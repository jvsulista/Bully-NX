#include "bully_http_parse.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void){
 BullyHttpResponse r;
 const char *s="HTTP/1.1 200 OK\r\nContent-Length: 5\r\nX-Test: hello\r\n\r\nabcde";
 assert(bully_http_parse((const unsigned char*)s,12,&r)==0);
 assert(bully_http_parse((const unsigned char*)s,strlen(s),&r)==1);
 assert(r.status==200&&r.has_length&&r.length==5&&!strcmp(r.reason,"OK")&&!strcmp(r.headers,"Content-Length:5\nX-Test:hello\n"));
 const char *bad="HTTP/1.1 200 OK\r\nContent-Length: 5\r\nContent-Length: 6\r\n\r\n";
 assert(bully_http_parse((const unsigned char*)bad,strlen(bad),&r)==-1);
 unsigned char c[]="3\r\nabc\r\n2\r\nde\r\n0\r\n\r\n";size_t n;
 assert(bully_http_dechunk(c,6,&n)==0);
 assert(bully_http_dechunk(c,sizeof c-1,&n)==1&&n==5&&!memcmp(c,"abcde",5));
 puts("HTTP response framing tests passed");return 0;
}
