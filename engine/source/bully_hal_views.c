/* Retained HAL view tree. Actual original handles, hierarchy, layout,
 * text, colours and packed-image metadata. The Android Canvas renderer and
 * input routing are separate work; do not claim these objects are visible. */
#include "bully_hal_views.h"
#include "so_util.h"
#include "bully_assets.h"
#include "bully_hal_atlas.h"
#include "bully_hal_measure.h"
#include "bully_hal_render.h"
#include "bully_hal_affine.h"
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
typedef struct {JObj *parent;JObj *children[MAX_CHILDREN];unsigned count;int attached,transformed;HalAffine matrix;} ViewTree;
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
 p->children[p->count++]=child;c->parent=o;
 static unsigned links;if(++links<=192){debugPrintf("[hal-tree] attach parent=%d child=%d class=%s\n",jni_get_field(o,"handle").i,jni_get_field(child,"handle").i,child->cls->name);}
 return 0;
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
 if(!strcmp(n,"setTransform")){
  if(!a)return bad(o,m,"missing transform");
  for(int i=0;i<6;i++)if(!isfinite(a[i].f)||fabsf(a[i].f)>1000000)return bad(o,m,"invalid transform");
  t->matrix=(HalAffine){a[0].f,a[1].f,a[2].f,a[3].f,a[4].f,a[5].f};t->transformed=1;
  return jv_none();
 }
 if(!strcmp(n,"setDebugString")){if(!a)return bad(o,m,"missing debug label");field_obj(o,"debugString",a[0].l);return jv_none();}
 if(!strcmp(n,"getDebugId")){
  JObj *label=jni_get_field(o,"debugString").l;
  return jv_l(label?jni_retain(label):jni_str_fmt("Handle %d",jni_get_field(o,"handle").i));
 }
 if(!strcmp(n,"setAntiFlicker")){field_int(o,"antiFlicker",1);return jv_none();}
 if(jni_is(o,HAL "andScreen")){
  if(!strcmp(n,"cleanup")||(!strcmp(n,"showLoadingGrid")&&a&&!a[0].z)){
   /* Android cleanup removes loadingScreenView and the inner view from
    * their parents; independently attached children of the outer
    * ContainerLayout remain. Never detach that entire container here. */
   field_int(o,"loadingGrid",0);field_int(o,"innerRemoved",1);
   debugPrintf("[hal-view] screen inner view cleaned handle=%d children=%u; outer container stays in viewport\n",jni_get_field(o,"handle").i,t->count);
   log_flush_ring();return jv_none();
  }
  if(!strcmp(n,"showLoadingGrid")&&a&&a[0].z){
   field_int(o,"loadingGrid",1);
   debugPrintf("[hal-view] screen requested original loading layout handle=%d (inflation pending)\n",jni_get_field(o,"handle").i);
   log_flush_ring();return jv_none();
  }
 }
 if(!strcmp(n,"setBounds")){
  if(!a)return bad(o,m,"invalid argument or state");
  const char *keys[]={"originX","originY","width","height","paddingR","paddingB"};
  for(int i=0;i<6;i++)if(!isfinite(a[i].f)||fabsf(a[i].f)>1000000)return bad(o,m,"invalid argument or state");
  int screen=jni_is(o,HAL "andScreen");
  for(int i=0;i<6;i++){
   float value=a[i].f;
   /* The retained tree uses the native screen origin. Applying the Java
    * andScreen loading-layout offset to the whole tree hid the first root
    * at -1280 on hardware. Keep that offset only for the loading layout. */
   if((i==2||i==3)&&value<0)value=600.0f;
   field_float(o,keys[i],value);
  }
  if(screen){
   field_float(o,"px",ha_loading_origin_x(a[0].f,a[2].f));
   field_float(o,"py",a[1].f);field_float(o,"pw",a[2].f);field_float(o,"ph",a[3].f);
  }
  field_int(o,"boundsSet",1);
   if(!screen&&t->parent&&a[2].f>=1000.0f&&a[3].f>=500.0f){
    static unsigned layout_changes;
    if(++layout_changes<=64)debugPrintf("[hal-layout] full view handle=%d parent=%d x=%.1f y=%.1f w=%.1f h=%.1f\n",jni_get_field(o,"handle").i,jni_get_field(t->parent,"handle").i,a[0].f,a[1].f,a[2].f,a[3].f);
   }
  if(screen){static unsigned changes;if(++changes<=16||changes%256==0){debugPrintf("[hal-geometry] screen bounds handle=%d x=%.1f y=%.1f w=%.1f h=%.1f loadingX=%.1f\n",jni_get_field(o,"handle").i,a[0].f,a[1].f,a[2].f,a[3].f,a[0].f-a[2].f);log_flush_ring();}}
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
/* ContainerLayout.updateLayoutParams in the APK maps its local rect with
 * matrix translation minus boundsRect.left/top. The Canvas offset matrix
 * then subtracts the mapped rectangle's origin, which the parent restores
 * through LayoutParams. Compose the equivalent matrix once per view. */
static HalAffine view_matrix(JObj *o,ViewTree *t,HalAffine parent){
 float x=vf(o,"originX"),y=vf(o,"originY");
 HalAffine local=ha_identity();
 /* After andScreen.cleanup the translated inner layout is gone, but the
  * outer Activity container still owns independently attached children.
  * Do not propagate the departed inner layout's translation to these
  * children (or to their input/clipping coordinates). Keep the original
  * bounds and callbacks intact. Before cleanup preserve the animation. */
 if(!t->parent&&jni_is(o,HAL "andScreen")&&jni_get_field(o,"innerRemoved").i)
  return parent;
 if(t->transformed){local=t->matrix;local.x-=x;local.y-=y;}
 else{local.x=x;local.y=y;}
 return ha_compose(parent,local);
}
static Clip mapped(HalAffine m,float w,float h){
 float x[4],y[4];ha_point(m,0,0,x,y);ha_point(m,w,0,x+1,y+1);
 ha_point(m,0,h,x+2,y+2);ha_point(m,w,h,x+3,y+3);
 float l=x[0],r=x[0],t=y[0],b=y[0];
 for(int i=1;i<4;i++){l=fminf(l,x[i]);r=fmaxf(r,x[i]);t=fminf(t,y[i]);b=fmaxf(b,y[i]);}
 return (Clip){l,t,r-l,b-t};
}
static void dimensions(JObj *o,int depth,Clip screen,float *w,float *h){
 *w=vf(o,"width");*h=vf(o,"height");
 if(depth==0&&!jni_get_field(o,"boundsSet").i){*w=screen.w;*h=screen.h;}
}
static int draw_view(JObj *o,HalAffine parent,Clip screen,Clip clip,float parent_alpha,int depth,int *remaining){
 ViewTree *t=tree(o);
 if(!t||depth>64||*remaining<=0||jni_get_field(o,"hidden").i)return 0;
 --*remaining;
 float w,h;dimensions(o,depth,screen,&w,&h);
 float alpha=parent_alpha*vf(o,"alpha");
 HalAffine m=view_matrix(o,t,parent);
 if(!isfinite(w+h+alpha+m.a+m.b+m.c+m.d+m.x+m.y)||alpha<=0)return 0;
 Clip inside=intersect(clip,mapped(m,fmaxf(w,0),fmaxf(h,0)));
 int visible=w>0&&h>0&&inside.w>0&&inside.h>0;
 int clips=jni_get_field(o,"clippingChildren").i;
 if(!visible&&clips)return 0;
 int count=0;
 if(visible){
  bully_hal_render_matrix(m);
  bully_hal_render_clip((int)floorf(inside.x),(int)floorf(inside.y),(int)ceilf(inside.x+inside.w)-(int)floorf(inside.x),(int)ceilf(inside.y+inside.h)-(int)floorf(inside.y));
  int inner_removed=jni_get_field(o,"innerRemoved").i;
  unsigned bg=(unsigned)jni_get_field(o,"backgroundColour").i;
  if(!inner_removed&&(bg>>24))bully_hal_render_rect(0,0,w,h,bg,alpha);
  JObj *image=jni_get_field(o,"backgroundImage").l;
  if(!image)image=jni_get_field(o,"normalImage").l;
  if(!inner_removed&&image)bully_hal_render_image(image,0,0,w,h,alpha);
  image=jni_get_field(o,"image").l;if(!inner_removed&&image)bully_hal_render_image(image,0,0,w,h,alpha);
  if(!inner_removed&&jni_is(o,HAL "andLabel"))bully_hal_draw_text(o,0,0,w,h,alpha);
  count=inner_removed?0:1;
 }
 Clip childclip=clips?inside:clip;
 for(unsigned i=0;i<t->count;i++)count+=draw_view(t->children[i],m,screen,childclip,alpha,depth+1,remaining);
 return count;
}
static int previous_visible=-1;
static unsigned empty_dumps;
static void geometry(JObj *o,int level,int *budget){
 ViewTree *t=tree(o);if(!t||level>2||*budget<=0)return;--*budget;
 debugPrintf("[hal-geometry] level=%d handle=%d bounds=(%.1f,%.1f %.1fx%.1f) alpha=%.2f hidden=%d clip=%d children=%u transform=%d\n",
 level,jni_get_field(o,"handle").i,vf(o,"originX"),vf(o,"originY"),vf(o,"width"),vf(o,"height"),vf(o,"alpha"),jni_get_field(o,"hidden").i,jni_get_field(o,"clippingChildren").i,t->count,t->transformed);
 for(unsigned i=0;i<t->count;i++)geometry(t->children[i],level+1,budget);
}
int bully_hal_views_draw(int width,int height){
 mutexLock(&view_lock);int limit=1024;
 Clip screen={0,0,(float)width,(float)height};
 int n=0;for(unsigned i=0;i<root_count;i++)n+=draw_view(roots[i],ha_identity(),screen,screen,1,0,&limit);
 if((previous_visible<0||previous_visible!=n)&&empty_dumps<12){int budget=24;debugPrintf("[hal-geometry] visible=%d previous=%d roots=%u\n",n,previous_visible,root_count);for(unsigned i=0;i<root_count;i++)geometry(roots[i],0,&budget);++empty_dumps;log_flush_ring();}
 previous_visible=n;dirty=0;mutexUnlock(&view_lock);return n;
}
void bully_hal_views_invalidate(void){mutexLock(&view_lock);dirty=1;mutexUnlock(&view_lock);}
static JObj *hit(JObj *o,HalAffine parent,Clip screen,Clip clip,float alpha,float sx,float sy,int depth,int *limit){
 ViewTree *t=tree(o);if(!t||depth>64||*limit<=0||jni_get_field(o,"hidden").i)return NULL;--*limit;
 float w,h;dimensions(o,depth,screen,&w,&h);alpha*=vf(o,"alpha");
 if(!isfinite(w+h+alpha)||alpha<=0||!jni_get_field(o,"userInteractionEnabled").i)return NULL;
 HalAffine m=view_matrix(o,t,parent);float lx,ly;
 if(!ha_inverse_point(m,sx,sy,&lx,&ly))return NULL;
 if(sx<clip.x||sy<clip.y||sx>=clip.x+clip.w||sy>=clip.y+clip.h)return NULL;
 int local=lx>=0&&ly>=0&&lx<w&&ly<h;
 int clips=jni_get_field(o,"clippingChildren").i;
 if(clips&&!local)return NULL;
 Clip childclip=clips?intersect(clip,mapped(m,fmaxf(w,0),fmaxf(h,0))):clip;
 for(unsigned i=t->count;i>0;i--){
  JObj *r=hit(t->children[i-1],m,screen,childclip,alpha,sx,sy,depth+1,limit);if(r)return r;
 }
 return local&&jni_is(o,HAL "andButton")?o:NULL;
}
JObj *bully_hal_views_hit_button(float x,float y,int w,int h){
 mutexLock(&view_lock);int limit=1024;Clip screen={0,0,(float)w,(float)h};
 JObj *r=root?hit(root,ha_identity(),screen,screen,1,x,y,0,&limit):NULL;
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
  if(attach_delivered<32){
   mutexLock(&view_lock);ViewTree *t=tree(o);JObj *p=t?t->parent:NULL;
   debugPrintf("[hal-tree] dispatch handle=%d parent=%d class=%s bounds=(%.1f %.1f %.1f %.1f)\n",handle,p?jni_get_field(p,"handle").i:0,o->cls->name,vf(o,"originX"),vf(o,"originY"),vf(o,"width"),vf(o,"height"));mutexUnlock(&view_lock);log_flush_ring();
  }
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
