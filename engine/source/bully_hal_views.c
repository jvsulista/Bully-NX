/* Retained HAL view tree. Actual original handles, hierarchy, layout,
 * text, colours and packed-image metadata. The Android Canvas renderer and
 * input routing are separate work; do not claim these objects are visible. */
#include "bully_hal_views.h"
#include "so_util.h"
#include "bully_assets.h"
#include "bully_hal_atlas.h"
#include "bully_hal_measure.h"
#include "bully_hal_render.h"
#include <switch.h>
#include "dcr_path.h"
#include "util.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define HAL "com/rockstargames/hal/"
#define VIEW HAL "andView"
#define IMAGE HAL "andImage"
#define MAX_CHILDREN 256
typedef struct {JObj *parent;JObj *children[MAX_CHILDREN];unsigned count;int attached;} ViewTree;
static JObj *root;
#define ROOT_MAX 32
static JObj *roots[ROOT_MAX];
static unsigned root_count;
static unsigned created;
static Mutex view_lock;
static int dirty;
static uintptr_t attach_callback;
static unsigned attach_delivered;
int bully_jni_exception_pending(void);
static ViewTree *tree(JObj *v){return v&&jni_is(v,VIEW)?v->p:NULL;}
static void field_obj(JObj *o,const char *name,JObj *v){jni_set_field(o,name,jv_l(v),1);}
static void field_int(JObj *o,const char *name,int v){jni_set_field(o,name,jv_i(v),0);}
static void field_float(JObj *o,const char *name,float v){jni_set_field(o,name,jv_f(v),0);}
static void free_view(JObj *o){
 ViewTree *t=o->p;if(!t)return;
 for(unsigned i=0;i<t->count;i++){ViewTree *c=tree(t->children[i]);if(c)c->parent=NULL;jni_release(t->children[i]);}
 free(t);o->p=NULL;
}
/* Match the physical attachment lifetime of the retained tree. */
static void clear_attachment(JObj *o,int depth){
 ViewTree *t=tree(o);if(!t||depth>64)return;
 t->attached=0;
 for(unsigned i=0;i<t->count;i++)clear_attachment(t->children[i],depth+1);
}
static int detach(JObj *o){
 ViewTree *t=tree(o);if(!t)return -1;
 if(t->parent){
  ViewTree *p=tree(t->parent);if(!p)return -1;
  unsigned i=0;while(i<p->count&&p->children[i]!=o)i++;
  if(i==p->count)return -1;
  clear_attachment(o,0);t->parent=NULL;memmove(p->children+i,p->children+i+1,(p->count-i-1)*sizeof p->children[0]);p->count--;jni_release(o);
 }else{
  for(unsigned i=0;i<root_count;i++)if(roots[i]==o){clear_attachment(o,0);debugPrintf("[hal-view] root detached handle=%d\n",jni_get_field(o,"handle").i);memmove(roots+i,roots+i+1,(root_count-i-1)*sizeof roots[0]);root_count--;root=root_count?roots[root_count-1]:NULL;jni_release(o);break;}
 }
 return 0;
}
static int add(JObj *o,JObj *child){
 ViewTree *p=tree(o),*c=tree(child);if(!p||!c||p->count==MAX_CHILDREN)return -1;
 for(JObj *v=o;v;){if(v==child)return -1;ViewTree *t=tree(v);v=t?t->parent:NULL;}
 jni_retain(child);
 if(detach(child)){jni_release(child);return -1;}
 p->children[p->count++]=child;c->parent=o;return 0;
}
static JObj *create(const char *cls,int handle){
 JObj *o=jni_new(cls);ViewTree *t=calloc(1,sizeof *t);
 if(!o||!t){free(t);jni_release(o);return NULL;}
 o->p=t;o->finalize=free_view;
 field_int(o,"handle",handle);field_float(o,"alpha",1.0f);field_int(o,"textColour",(int)0xff000000u);
 field_int(o,"userInteractionEnabled",1);field_int(o,"clippingChildren",1);
 if(++created==1||created%32==0){debugPrintf("[hal-view] original handles created=%u (last %s #%d)\n",created,cls,handle);log_flush_ring();}
 return o;
}
static int argb(const jvalue *a){
 return (int)(((uint32_t)a[0].i&255)<<24|((uint32_t)a[1].i&255)<<16|((uint32_t)a[2].i&255)<<8|((uint32_t)a[3].i&255));
}
static jvalue bad(JObj *o,const JMethod *m,const char *reason){
 debugPrintf("[hal-view] invalid %s.%s on %s: %s\n",m->cls->name,m->name,o?o->cls->name:"null",reason);log_flush_ring();
 jni_throw("java/lang/IllegalArgumentException","Invalid HAL view operation");return jv_none();
}
static jvalue view_call(JObj *o,const jvalue *a,const JMethod *m){
 const char *n=m->name;
 if(!strcmp(n,"createView"))return a?jv_l(create(m->cls->name,a[0].i)):bad(o,m,"invalid argument or state");
 if(!strcmp(n,"removeViewFromScreen")){
  JObj *child=a?a[0].l:NULL;if(!tree(child))return bad(o,m,"invalid screen");
  for(unsigned i=0;i<root_count;i++)if(roots[i]==child){detach(child);break;}
  return jv_none();
 }
 if(!strcmp(n,"addViewToScreen")){
  JObj *v=a?a[0].l:NULL;if(!tree(v)){debugPrintf("[hal-view] addViewToScreen: invalid root (original catches)\n");log_flush_ring();return jv_none();}
  for(unsigned i=0;i<root_count;i++)if(roots[i]==v)return jv_none();
  if(root_count==ROOT_MAX)return bad(o,m,"screen capacity");
  jni_retain(v);if(detach(v)){jni_release(v);return bad(o,m,"invalid argument or state");}
  roots[root_count++]=v;root=v;debugPrintf("[hal-view] root attached handle=%d\n",jni_get_field(v,"handle").i);log_flush_ring();return jv_none();
 }
 if(!strcmp(n,"invalidateHierarchy")&&m->is_static){dirty=1;return jv_none();}
 ViewTree *t=tree(o);if(!t)return bad(o,m,"invalid argument or state");
 if(!strcmp(n,"getHandle"))return jni_get_field(o,"handle");
 if(!strcmp(n,"getAlpha"))return jni_get_field(o,"alpha");
 if(!strcmp(n,"getHidden"))return jv_z(jni_get_field(o,"hidden").i!=0);
 if(!strcmp(n,"setHidden")){
  if(!a)return bad(o,m,"missing visibility");
  field_int(o,"hidden",a[0].z!=0);return jv_none();
 }
 if(!strcmp(n,"invalidateHierarchy")||!strcmp(n,"recalcLayout")){dirty=1;return jv_none();}
 if(!strcmp(n,"sendViewToBack")){
  JObj *child=a?a[0].l:NULL;
  for(unsigned i=0;i<t->count;i++)if(t->children[i]==child){
   memmove(t->children+1,t->children,i*sizeof t->children[0]);t->children[0]=child;return jv_none();
  }
  return bad(o,m,"child not in container");
 }
 if(!strcmp(n,"addSubview")){
  if(!a||add(o,a[0].l)){debugPrintf("[hal-view] addSubview: original caught invalid child/parent for handle %d\n",jni_get_field(o,"handle").i);log_flush_ring();}
  return jv_none();
 }
 if(!strcmp(n,"removeFromSuperview")){
  int found=0;for(unsigned i=0;i<root_count;i++)if(roots[i]==o)found=1;
  if(!t->parent&&!found){debugPrintf("[hal-view] removeFromSuperview: no parent\n");return jv_none();}
  return !detach(o)?jv_none():bad(o,m,"inconsistent parent");
 }
 if(!strcmp(n,"removeAllSubviews")){
  while(t->count){JObj *c=t->children[t->count-1];if(detach(c))return bad(o,m,"invalid argument or state");}
  return jv_none();
 }
 if(!strcmp(n,"setBounds")){
  if(!a)return bad(o,m,"invalid argument or state");
  const char *keys[]={"originX","originY","width","height","paddingR","paddingB"};
  for(int i=0;i<6;i++)if(!isfinite(a[i].f)||fabsf(a[i].f)>1000000)return bad(o,m,"invalid argument or state");
  for(int i=0;i<6;i++)field_float(o,keys[i],(i==2||i==3)&&a[i].f<0?600.0f:a[i].f);
  return jv_none();
 }
 if(!strcmp(n,"setBackgroundColour")||!strcmp(n,"setTextColour")){
  if(!a)return bad(o,m,"invalid argument or state");
  field_int(o,!strcmp(n,"setTextColour")?"textColour":"backgroundColour",argb(a));return jv_none();
 }
 if(!strcmp(n,"setAlpha")||!strcmp(n,"setTextSize")){
  if(!a||!isfinite(a[0].f))return bad(o,m,"invalid argument or state");
  field_float(o,!strcmp(n,"setAlpha")?"alpha":"sizeFromHal",a[0].f);return jv_none();
 }
 if(!strcmp(n,"getTextWidth")||!strcmp(n,"getTextHeight")){
  int w,h;if(bully_hal_measure(o,1,&w,&h))return bad(o,m,"local font measurement failed");
  return jv_i(!strcmp(n,"getTextWidth")?w:h);
 }
 if(!strcmp(n,"getCachedW"))return jni_get_field(o,"cachedW");
 if(!strcmp(n,"getCachedH"))return jni_get_field(o,"cachedH");
 if(!strcmp(n,"setAutoResize")){
  int w,h;if(!a||bully_hal_measure(o,0,&w,&h))return bad(o,m,"local font autoresize failed");
  field_int(o,"autoResize",a[0].i);field_int(o,"cachedW",w);field_int(o,"cachedH",h);return jv_none();
 }
 if(!strcmp(n,"setFont")){
  if(!a)return bad(o,m,"invalid argument or state");
  field_obj(o,"fontName",a[0].l);field_obj(o,"fontStyle",a[1].l);field_obj(o,"fontFile",a[2].l);return jv_none();
 }
 if(!strcmp(n,"setBackgroundImages")){
  if(!a)return bad(o,m,"invalid argument or state");
  field_obj(o,"normalImage",a[0].l);field_obj(o,"pressedImage",a[1].l);return jv_none();
 }
 if(!strcmp(n,"setHorizontal")){
  if(!a)return bad(o,m,"invalid argument or state");
  field_int(o,"horizontal",a[0].z);field_int(o,"scrollEnabled",a[1].z);return jv_none();
 }
 if(!strcmp(n,"setNumberInput")){field_int(o,"numberInput",1);return jv_none();}
 /* Keep exact requested view state. No display, focus or text-entry
  * completion is fabricated. Text measurement remains unimplemented. */
 const struct {const char *method,*field;int type;} map[]={
  {"setText","text",1},{"setImage","image",1},{"setBackgroundImage","backgroundImage",1},
  {"setWatermarkText","watermark",1},{"setNextFocusView","nextFocusView",1},
  {"createLoadingScreen","screenName",1},{"showLoadingGrid","loadingGrid",2},
  {"setUserInteractionEnabled","userInteractionEnabled",2},{"clipChildren","clippingChildren",2},
  {"setEmail","emailInput",2},{"setPassword","passwordInput",2},
  {"setMaxLength","maxLength",0},{"setAutoResize","autoResize",0},{"setTextAlignment","textAlignment",0}
 };
 for(unsigned i=0;i<sizeof map/sizeof map[0];i++)if(!strcmp(n,map[i].method)){
  if(!a)return bad(o,m,"invalid argument or state");
  if(map[i].type==1)field_obj(o,map[i].field,a[0].l);
  else field_int(o,map[i].field,map[i].type==2?a[0].z:a[0].i);
  return jv_none();
 }
 return bad(o,m,"invalid argument or state");
}
jvalue bully_j_hal_image(JObj *o,const jvalue *a,const JMethod *m){
 (void)o;(void)m;
 /* DEX: first argument image name, second texture atlas basename.
  * Original catches image creation exceptions and returns null. */
 if(!a||!a[1].l||!jni_is(a[1].l,"java/lang/String")||
    (a[0].l&&!jni_is(a[0].l,"java/lang/String"))){
  debugPrintf("[hal-image] invalid unpackImage arguments (caught by original)\n");log_flush_ring();return jv_l(NULL);
 }
 const char *name=jni_utf(a[1].l);
 if(!*name||strlen(name)>220||strchr(name,'/')||strchr(name,'\\')||strstr(name,"..")){
  debugPrintf("[hal-image] invalid atlas basename (caught by original)\n");log_flush_ring();return jv_l(NULL);
 }
 char path[256];snprintf(path,sizeof path,"images/%s.png",name);
 static char verified[32][256];static unsigned num;
 unsigned i=0;while(i<num&&strcmp(verified[i],path))i++;
 if(i==num){
  if(num>=32){debugPrintf("[hal-image] atlas registry full\n");return jv_l(NULL);}
  void *asset=bully_asset_open_apk(dcr_apk_path(),path,2);
  if(!asset){debugPrintf("[hal-image] missing atlas %s\n",path);log_flush_ring();return jv_l(NULL);}
  b_AAsset_close(asset);strcpy(verified[num++],path);
  debugPrintf("[hal-image] verified atlas %s\n",path);log_flush_ring();
 }
 JObj *image=jni_new(IMAGE);if(!image)return jv_l(NULL);
 field_obj(image,"atlasName",a[1].l);field_obj(image,"imageName",a[0].l);
 const char *keys[]={"x","y","packedWidth","packedHeight","offsetX","offsetY","width","height","flags"};
 for(i=0;i<9;i++)field_int(image,keys[i],a[i+2].i);
 return jv_l(image);
}

jvalue bully_j_hal_view(JObj *o,const jvalue *a,const JMethod *m){
 mutexLock(&view_lock);
 jvalue r=view_call(o,a,m);
 if(m->ret=='V'||!strcmp(m->name,"createView"))dirty=1;
 mutexUnlock(&view_lock);return r;
}
int bully_hal_views_dirty(void){
 mutexLock(&view_lock);int r=dirty;mutexUnlock(&view_lock);return r;
}
typedef struct {float x,y,w,h;} Clip;
static Clip intersect(Clip a,Clip b){
 float x=fmaxf(a.x,b.x),y=fmaxf(a.y,b.y),r=fminf(a.x+a.w,b.x+b.w),bottom=fminf(a.y+a.h,b.y+b.h);
 return (Clip){x,y,fmaxf(0,r-x),fmaxf(0,bottom-y)};
}
static float vf(JObj *o,const char *n){return jni_get_field(o,n).f;}
static int draw_view(JObj *o,float px,float py,Clip clip,float parent_alpha,int depth,int *remaining){
 ViewTree *t=tree(o);
 if(!t||depth>64||*remaining<=0||jni_get_field(o,"hidden").i)return 0;
 --*remaining;
 float x=px+vf(o,"originX"),y=py+vf(o,"originY"),w=vf(o,"width"),h=vf(o,"height"),alpha=parent_alpha*vf(o,"alpha");
 if(depth==0&&(w<=0||h<=0)){w=clip.w;h=clip.h;}
 if(!isfinite(x+y+w+h+alpha)||w<=0||h<=0||alpha<=0)return 0;
 Clip bounds={x,y,w,h},inside=intersect(clip,bounds);
 if(inside.w<=0||inside.h<=0)return 0;
 bully_hal_render_clip((int)inside.x,(int)inside.y,(int)ceilf(inside.w),(int)ceilf(inside.h));
 unsigned bg=(unsigned)jni_get_field(o,"backgroundColour").i;
 if(bg>>24)bully_hal_render_rect(x,y,w,h,bg,alpha);
 JObj *image=jni_get_field(o,"backgroundImage").l;
 if(!image)image=jni_get_field(o,"normalImage").l;
 if(image)bully_hal_render_image(image,x,y,w,h,alpha);
 image=jni_get_field(o,"image").l;if(image)bully_hal_render_image(image,x,y,w,h,alpha);
 if(jni_is(o,HAL "andLabel"))bully_hal_draw_text(o,x,y,w,h,alpha);
 Clip childclip=jni_get_field(o,"clippingChildren").i?inside:clip;
 int count=1;
 for(unsigned i=0;i<t->count;i++)count+=draw_view(t->children[i],x,y,childclip,alpha,depth+1,remaining);
 return count;
}
int bully_hal_views_draw(int width,int height){
 mutexLock(&view_lock);int limit=1024;
 int n=0;for(unsigned i=0;i<root_count;i++)n+=draw_view(roots[i],0,0,(Clip){0,0,(float)width,(float)height},1,0,&limit);
 dirty=0;mutexUnlock(&view_lock);return n;
}

void bully_hal_views_invalidate(void){mutexLock(&view_lock);dirty=1;mutexUnlock(&view_lock);}
static JObj *hit(JObj *o,float px,float py,Clip clip,float alpha,float sx,float sy,int depth,int *limit){
 ViewTree *t=tree(o);if(!t||depth>64||*limit<=0||jni_get_field(o,"hidden").i)return NULL;--*limit;
 float x=px+vf(o,"originX"),y=py+vf(o,"originY"),w=vf(o,"width"),h=vf(o,"height");
 alpha*=vf(o,"alpha");
 if(depth==0&&(w<=0||h<=0)){w=clip.w;h=clip.h;}
 if(!isfinite(x+y+w+h+alpha)||w<=0||h<=0||alpha<=0||!jni_get_field(o,"userInteractionEnabled").i)return NULL;
 Clip inside=intersect(clip,(Clip){x,y,w,h});
 if(inside.w<=0||inside.h<=0)return NULL;
 Clip childclip=jni_get_field(o,"clippingChildren").i?inside:clip;
 for(unsigned i=t->count;i>0;i--){
  JObj *r=hit(t->children[i-1],x,y,childclip,alpha,sx,sy,depth+1,limit);if(r)return r;
 }
 if(sx>=inside.x&&sy>=inside.y&&sx<inside.x+inside.w&&sy<inside.y+inside.h&&jni_is(o,HAL "andButton"))return o;
 return NULL;
}
JObj *bully_hal_views_hit_button(float x,float y,int w,int h){
 mutexLock(&view_lock);int limit=1024;
 /* Only the top attached root receives input; do not click through a modal. */
 JObj *r=root?hit(root,0,0,(Clip){0,0,(float)w,(float)h},1,x,y,0,&limit):NULL;
 if(r)jni_retain(r);
 mutexUnlock(&view_lock);return r;
}

/* DEX andViewImpl (including andScreen), andLabelImpl and
 * andDropDownListImpl call native onAttachedToWindow(handle). Other
 * widgets have different callbacks: do not invent attachment notifications.
 * Defer until the original caller has returned and its native handle exists. */
int bully_hal_views_prepare(so_module *game){
 if(!game||game->state!=SO_SEALED||!game->inited||attach_callback)return -1;
 uintptr_t a=so_try_find_addr_rx(game,"Java_com_rockstargames_hal_andView_onAttachedToWindow");
 uintptr_t b=(uintptr_t)game->load_virtbase,p=a&~(uintptr_t)1;
 if(a!=b+0x34b785u||p<b||so_find_module_by_addr((void*)p)!=game)return -1;
 uint64_t off=p-b;
 for(int i=0;i<game->phnum;i++){
  const Elf32_Phdr *s=&game->phdr[i];
  if(s->p_type==PT_LOAD&&(s->p_flags&PF_X)&&off>=s->p_vaddr&&off+2<=(uint64_t)s->p_vaddr+s->p_memsz){attach_callback=a;return 0;}
 }
 return -1;
}
static int receives_attach(JObj *o){
 const char *c=o->cls->name;
 return !strcmp(c,HAL "andView")||!strcmp(c,HAL "andScreen")||
        !strcmp(c,HAL "andLabel")||!strcmp(c,HAL "andDropDownList");
}
static JObj *next_attachment(JObj *o,int depth,int *budget){
 ViewTree *t=tree(o);if(!t||depth>64||*budget<=0)return NULL;
 --*budget;
 if(!t->attached){
  t->attached=1;
  if(receives_attach(o))return jni_retain(o);
 }
 for(unsigned i=0;i<t->count;i++){
  JObj *r=next_attachment(t->children[i],depth+1,budget);if(r)return r;
 }
 return NULL;
}
int bully_hal_views_dispatch_attachments(void){
 if(!attach_callback)return -1;
 for(int n=0;n<32;n++){
  mutexLock(&view_lock);
  JObj *o=NULL;int budget=2048;
  for(unsigned i=0;i<root_count&&!o;i++)o=next_attachment(roots[i],0,&budget);
  mutexUnlock(&view_lock);
  if(!o)break;
  jint handle=jni_get_field(o,"handle").i;
  /* Native callback may synchronously change the view tree. No view lock held. */
  ((void(*)(void*,JObj*,jint))attach_callback)(g_jni_env,o,handle);
  jni_release(o);
  if(bully_jni_exception_pending()){jni_exception_report("andView.onAttachedToWindow");log_flush_ring();return -2;}
  if(++attach_delivered<=8||attach_delivered%32==0){
   debugPrintf("[hal-view] original attachment delivered handle=%d total=%u\n",handle,attach_delivered);log_flush_ring();
  }
 }
 return 0;
}
