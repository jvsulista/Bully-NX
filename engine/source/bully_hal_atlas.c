/* TextureAtlasCache uses byte-count LRU eviction, as in the APK DEX.
 * Pixel storage is actual decoded local APK data, never a dummy bitmap. */
#include "bully_hal_atlas.h"
#include "bully_png.h"
#include "bully_assets.h"
#include "dcr_path.h"
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define ATLAS "com/rockstargames/hal/TextureAtlas"
#define CACHE "com/rockstargames/hal/TextureAtlasCache"
#define BITMAP "android/graphics/Bitmap"
#define CAP (32u*1024u*1024u)
#define SLOTS 32
typedef struct {JObj *key,*image;uint64_t tick;size_t bytes;} Slot;
typedef struct {Mutex lock;uint64_t tick;size_t used;Slot slots[SLOTS];} Cache;
static JObj *cache;
static void free_image(JObj *o){BullyPng *p=o->p;if(p){bully_png_free(p);free(p);}o->p=NULL;}
static void remove_slot(Cache *c,int i){
 Slot *s=&c->slots[i];if(!s->key)return;
 c->used-=s->bytes;jni_release(s->key);jni_release(s->image);memset(s,0,sizeof *s);
}
static int evict_oldest(Cache *c){
 int k=-1;for(int i=0;i<SLOTS;i++)if(c->slots[i].key&&(k<0||c->slots[i].tick<c->slots[k].tick))k=i;
 if(k>=0)remove_slot(c,k);
 return k;
}
static void free_cache(JObj *o){
 Cache *c=o->p;if(c){for(int i=0;i<SLOTS;i++)remove_slot(c,i);free(c);}o->p=NULL;
}
JObj *bully_atlas_cache_new(void){
 if(cache)return jni_retain(cache);
 JObj *o=jni_new(CACHE);Cache *c=calloc(1,sizeof *c);
 if(!o||!c){jni_release(o);free(c);return NULL;}
 o->p=c;o->finalize=free_cache;mutexInit(&c->lock);
 cache=jni_retain(o);return o;
}
static JObj *load(JObj *a){
 JObj *n=jni_get_field(a,"bitmapName").l;
 if(!n||!jni_is(n,"java/lang/String"))return NULL;
 const char *name=jni_utf(n);
 if(!*name||strlen(name)>230||strchr(name,'/')||strchr(name,'\\')||strstr(name,".."))return NULL;
 char path[256];snprintf(path,sizeof path,"images/%s",name);
 int flags=jni_get_field(a,"flags").i;float scale=jni_get_field(a,"scale").f;
 if(!isfinite(scale)||scale<=0)return NULL;
 unsigned sample=flags==0?1:scale<0.25f?4:scale<0.5f?2:1;
 void *asset=bully_asset_open_apk(dcr_apk_path(),path,2);if(!asset)return NULL;
 int32_t bytes=b_AAsset_getLength(asset);
 unsigned char *data=bytes>0&&bytes<=16*1024*1024?malloc((size_t)bytes):NULL;
 BullyPng *p=calloc(1,sizeof *p);JObj *image=NULL;
 if(data&&p&&b_AAsset_read(asset,data,(size_t)bytes)==bytes&&!bully_png_decode(data,(size_t)bytes,sample,p)){
  image=jni_new(BITMAP);if(image){image->p=p;image->finalize=free_image;p=NULL;}
 }
 if(p){bully_png_free(p);free(p);}free(data);b_AAsset_close(asset);
 return image;
}
static JObj *get_cached(JObj *a){
 if(!cache||!cache->p||!a||!jni_is(a,ATLAS))return NULL;
 Cache *c=cache->p;mutexLock(&c->lock);
 for(int i=0;i<SLOTS;i++)if(c->slots[i].key==a){
  c->slots[i].tick=++c->tick;JObj *r=jni_retain(c->slots[i].image);mutexUnlock(&c->lock);return r;
 }
 JObj *image=load(a);if(!image){mutexUnlock(&c->lock);return NULL;}
 BullyPng *p=image->p;size_t bytes=p->bytes;
 while(c->used+bytes>CAP&&evict_oldest(c)>=0){}
 if(bytes<=CAP){
  int k=-1;for(int i=0;i<SLOTS;i++)if(!c->slots[i].key){k=i;break;}
  if(k<0)k=evict_oldest(c);
  if(k>=0){c->slots[k]=(Slot){jni_retain(a),jni_retain(image),++c->tick,bytes};c->used+=bytes;}
 }
 mutexUnlock(&c->lock);return image;
}
jvalue bully_j_atlas(JObj *o,const jvalue *a,const JMethod *m){
 const char *n=m->name;
 if(!strcmp(n,"setParameters")){
  if(!o||!a||!a[0].l||!jni_is(a[0].l,"java/lang/String"))return jv_none();
  if(cache&&cache->p){Cache *c=cache->p;mutexLock(&c->lock);for(int i=0;i<SLOTS;i++)if(c->slots[i].key==o)remove_slot(c,i);mutexUnlock(&c->lock);}
  jni_set_field(o,"bitmapName",a[0],1);jni_set_field(o,"flags",a[1],0);jni_set_field(o,"scale",a[2],0);
  return jv_none();
 }
 if(!strcmp(n,"evictAll")){
  if(o&&o==cache&&o->p){Cache *c=o->p;mutexLock(&c->lock);for(int i=0;i<SLOTS;i++)remove_slot(c,i);mutexUnlock(&c->lock);}
  return jv_none();
 }
 JObj *key=!strcmp(n,"get")?(a?a[0].l:NULL):o;
 if(!key||!jni_is(key,ATLAS))return jv_l(NULL);
 JObj *image=!strcmp(n,"loadImage")?load(key):get_cached(key);
 if(!image)jni_throw("java/io/IOException","Unable to decode local texture atlas");
 return jv_l(image);
}
jvalue bully_j_bitmap(JObj *o,const jvalue *a,const JMethod *m){
 (void)a;if(!o||!jni_is(o,BITMAP)||!o->p)return jv_i(0);
 BullyPng *p=o->p;
 if(!strcmp(m->name,"getWidth"))return jv_i(p->w);
 if(!strcmp(m->name,"getHeight"))return jv_i(p->h);
 if(!strcmp(m->name,"getByteCount"))return jv_i((jint)p->bytes);
 return jv_i(0);
}
