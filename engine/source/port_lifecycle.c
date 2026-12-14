/* Required runtime contracts. No fake Java handlers; the lifecycle is not
 * enabled until real methods have been implemented. */
#include "jni.h"
#include "bully_java_assets.h"
#include "bully_java_files.h"
#include "bully_app_info.h"
#include "bully_display.h"
#include "bully_java_egl.h"
#include "bully_activity_gl.h"
#include "bully_activity_storage.h"
#include "bully_activity_service.h"
#include "bully_hal_prefs.h"
#include "bully_hal_context.h"
#include "bully_hal_loop.h"
#include "bully_hal_file.h"
#include "bully_hal_views.h"
#include "bully_hal_http.h"
#include "bully_hal_atlas.h"
#include "bully_hal_layout.h"
#include "bully_gamepad.h"
#include "bully_nvutil.h"
#include <unistd.h>
#include "rt_cfg.h"
#include "watchdog.h"
#include "dcr_path.h"
#include "dcr_setup.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>
/* File objects hold Android-side paths; native file I/O translates them
 * through dcr_translate_path. Never invent directory success. */
static void free_path(JObj *o) { free(o->p); }
static jvalue make_dir(const char *path) {
  char buf[DCR_PATH_MAX];
  const char *real=dcr_translate_path(path,buf,sizeof buf);
  struct stat st;
  if(!real) return jv_l(NULL);
  rt_mkdirs(real);
  if(stat(real,&st)!=0 || !S_ISDIR(st.st_mode)) {
    jni_throw("java/io/IOException","Unable to create app storage directory");
    return jv_l(NULL);
  }
  JObj *o=jni_new("java/io/File");
  if(!o) return jv_l(NULL);
  size_t n=strlen(path)+1;
  o->p=malloc(n);
  if(!o->p){jni_release(o);return jv_l(NULL);}
  memcpy(o->p,path,n); o->finalize=free_path;
  return jv_l(o);
}
static jvalue files_dir(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)a;(void)m;return make_dir(DCR_ANDROID_FILES);
}
static jvalue cache_dir(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)a;(void)m;return make_dir(DCR_ANDROID_CACHE);
}
static jvalue external_dir(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)m;
  const char *type=a&&a[0].l?jni_utf(a[0].l):"";
  if(!*type) return make_dir(DCR_ANDROID_EXT_FILES);
  if(strchr(type,'/')||strchr(type,'\\')||!strcmp(type,".")||!strcmp(type,"..")) return jv_l(NULL);
  char path[512];
  int n=snprintf(path,sizeof path,"%s/%s",DCR_ANDROID_EXT_FILES,type);
  return n<0||(size_t)n>=sizeof path?jv_l(NULL):make_dir(path);
}
static jvalue obb_dir(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)a;(void)m;
  return make_dir("/storage/emulated/0/Android/obb/" PORT_PACKAGE);
}
static jvalue file_path(JObj *o,const jvalue *a,const JMethod *m) {
  (void)a;(void)m;
  if(!o||!o->p) {jni_throw("java/lang/IllegalStateException","Uninitialized File");return jv_l(NULL);}
  return jv_l(jni_str((const char*)o->p));
}
static jvalue assets(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)a;(void)m;
  const char *apk=dcr_apk_path();
  return apk&&*apk?jv_l(jni_singleton("android/content/res/AssetManager")):jv_l(NULL);
}
static jvalue package_name(JObj *o,const jvalue *a,const JMethod *m) {
  (void)o;(void)a;(void)m;
  return jv_l(jni_str(PORT_PACKAGE));
}
/* Only read metadata of files in this port's own storage tree. */
static jvalue file_stat(JObj *o,const jvalue *a,const JMethod *m) {
  (void)a;
  if(!o||!jni_is(o,"java/io/File")||!o->p)return jv_i(0);
  const char *path=o->p;
  /* Reject traversal before translating. File metadata must not escape root. */
  if(strstr(path,"..")||strchr(path,'\\'))return jv_i(0);
  char buf[DCR_PATH_MAX];
  const char *real=dcr_translate_path(path,buf,sizeof buf);
  const char *root=dcr_game_root();size_t n=strlen(root);
  if(!real||strncmp(real,root,n)||(real[n]&&real[n]!='/'))return jv_i(0);
  struct stat st;
  int ok=stat(real,&st)==0;
  if(!strcmp(m->name,"length"))return jv_j(ok&&S_ISREG(st.st_mode)?st.st_size:0);
  if(!strcmp(m->name,"lastModified"))return jv_j(ok?(jlong)st.st_mtime*1000:0);
  if(!strcmp(m->name,"isDirectory"))return jv_z(ok&&S_ISDIR(st.st_mode));
  if(!strcmp(m->name,"isFile"))return jv_z(ok&&S_ISREG(st.st_mode));
  if(!strcmp(m->name,"canRead"))return jv_z(ok&&access(real,R_OK)==0);
  return jv_z(ok);
}
const JMethodDef jni_method_defs[]={
  {"com/rockstargames/hal/andView","setTransform","(FFFFFF)V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","setDebugString","(Ljava/lang/String;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","getDebugId","()Ljava/lang/String;",bully_j_hal_view},
  {"com/rockstargames/hal/andView","setAntiFlicker","()V",bully_j_hal_view},
  {"com/rockstargames/hal/andScreen","cleanup","()V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","getHandle","()I",bully_j_hal_view},
  {"com/rockstargames/hal/andView","getAlpha","()F",bully_j_hal_view},
  {"com/rockstargames/hal/andView","getHidden","()Z",bully_j_hal_view},
  {"com/rockstargames/hal/andView","setHidden","(Z)V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","invalidateHierarchy","()V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","recalcLayout","()V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","sendViewToBack","(Lcom/rockstargames/hal/andView;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andViewManager","invalidateHierarchy","()V",bully_j_hal_view},
  {"com/rockstargames/hal/ActivityWrapper","getTransitioning","()Z",bully_j_hal_context},
  {"com/rockstargames/hal/ActivityWrapper","setTransitioning","(Z)V",bully_j_hal_context},
  {"com/rockstargames/hal/andViewManager","removeViewFromScreen","(Lcom/rockstargames/hal/andView;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andLabel","getTextWidth","()I",bully_j_hal_view},
  {"com/rockstargames/hal/andLabel","getTextHeight","()I",bully_j_hal_view},
  {"com/rockstargames/hal/andLabel","getCachedW","()I",bully_j_hal_view},
  {"com/rockstargames/hal/andLabel","getCachedH","()I",bully_j_hal_view},
  {"com/rockstargames/hal/andView","createView","(I)Lcom/rockstargames/hal/andView;",bully_j_hal_view},
  {"com/rockstargames/hal/andScreen","createView","(I)Lcom/rockstargames/hal/andScreen;",bully_j_hal_view},
  {"com/rockstargames/hal/andScrollView","createView","(I)Lcom/rockstargames/hal/andScrollView;",bully_j_hal_view},
  {"com/rockstargames/hal/andImageView","createView","(I)Lcom/rockstargames/hal/andImageView;",bully_j_hal_view},
  {"com/rockstargames/hal/andLabel","createView","(I)Lcom/rockstargames/hal/andLabel;",bully_j_hal_view},
  {"com/rockstargames/hal/andTextInput","createView","(I)Lcom/rockstargames/hal/andTextInput;",bully_j_hal_view},
  {"com/rockstargames/hal/andButton","createView","(I)Lcom/rockstargames/hal/andButton;",bully_j_hal_view},
  {"com/rockstargames/hal/andDropDownList","createView","(I)Lcom/rockstargames/hal/andDropDownList;",bully_j_hal_view},
  {"com/rockstargames/hal/andSpinner","createView","(I)Lcom/rockstargames/hal/andSpinner;",bully_j_hal_view},
  {"com/rockstargames/hal/andViewManager","addViewToScreen","(Lcom/rockstargames/hal/andView;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","setBounds","(FFFFFF)V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","setBackgroundColour","(IIII)V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","addSubview","(Lcom/rockstargames/hal/andView;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","removeFromSuperview","()V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","removeAllSubviews","()V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","setAlpha","(F)V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","clipChildren","(Z)V",bully_j_hal_view},
  {"com/rockstargames/hal/andView","setUserInteractionEnabled","(Z)V",bully_j_hal_view},
  {"com/rockstargames/hal/andScreen","createLoadingScreen","(Ljava/lang/String;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andScreen","showLoadingGrid","(Z)V",bully_j_hal_view},
  {"com/rockstargames/hal/andScrollView","setHorizontal","(ZZ)V",bully_j_hal_view},
  {"com/rockstargames/hal/andImageView","setImage","(Lcom/rockstargames/hal/andImage;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andLabel","setText","(Ljava/lang/String;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andLabel","setTextColour","(IIII)V",bully_j_hal_view},
  {"com/rockstargames/hal/andLabel","setTextSize","(F)V",bully_j_hal_view},
  {"com/rockstargames/hal/andLabel","setAutoResize","(I)V",bully_j_hal_view},
  {"com/rockstargames/hal/andLabel","setTextAlignment","(I)V",bully_j_hal_view},
  {"com/rockstargames/hal/andLabel","setFont","(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andTextInput","setWatermarkText","(Ljava/lang/String;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andTextInput","setBackgroundImage","(Lcom/rockstargames/hal/andImage;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andTextInput","setEmail","(Z)V",bully_j_hal_view},
  {"com/rockstargames/hal/andTextInput","setPassword","(Z)V",bully_j_hal_view},
  {"com/rockstargames/hal/andTextInput","setMaxLength","(I)V",bully_j_hal_view},
  {"com/rockstargames/hal/andTextInput","setNumberInput","()V",bully_j_hal_view},
  {"com/rockstargames/hal/andTextInput","setNextFocusView","(Lcom/rockstargames/hal/andView;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andButton","setBackgroundImages","(Lcom/rockstargames/hal/andImage;Lcom/rockstargames/hal/andImage;)V",bully_j_hal_view},
  {"com/rockstargames/hal/andImage","unpackImage","(Ljava/lang/String;Ljava/lang/String;IIIIIIIII)Lcom/rockstargames/hal/andImage;",bully_j_hal_image},
  {"com/rockstargames/hal/andHttp","GET","(ILjava/lang/String;Ljava/lang/String;)V",bully_j_hal_http},
  {"com/rockstargames/hal/andHttp","HEAD","(ILjava/lang/String;)V",bully_j_hal_http},
  {"com/rockstargames/hal/andHttp","POST","(ILjava/lang/String;Ljava/lang/String;[B)V",bully_j_hal_http},
  {"com/rockstargames/hal/andHttp","cancelConnection","(I)V",bully_j_hal_http},
  {"com/rockstargames/hal/andFile","getFile","(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)[B",bully_j_hal_get_file},
  {"com/rockstargames/hal/andThread","runOnMainThread","(II)V",bully_j_hal_thread},
  {"com/rockstargames/hal/andThread","setRunning","(Z)V",bully_j_hal_thread},
  {"com/rockstargames/hal/ActivityWrapper","getTotalMemoryBytes","()J",bully_j_hal_context},
  {"com/rockstargames/hal/ActivityWrapper","addUpdateCallback","()V",bully_j_hal_schedule},
  {"com/rockstargames/hal/ActivityWrapper","getWindowWidth","()I",bully_j_hal_context},
  {"com/rockstargames/hal/ActivityWrapper","getWindowHeight","()I",bully_j_hal_context},
  {"com/rockstargames/hal/ActivityWrapper","getScale","()F",bully_j_hal_context},
  {"com/nvidia/devtech/NvUtil","getInstance","()Lcom/nvidia/devtech/NvUtil;",bully_j_nvutil},
  {"com/nvidia/devtech/NvUtil","setActivity","(Landroid/app/Activity;)V",bully_j_nvutil},
  {"com/nvidia/devtech/NvUtil","setAppLocalValue","(Ljava/lang/String;Ljava/lang/String;)V",bully_j_nvutil},
  {"com/nvidia/devtech/NvUtil","getAppLocalValue","(Ljava/lang/String;)Ljava/lang/String;",bully_j_nvutil},
  {"com/nvidia/devtech/NvUtil","hasAppLocalValue","(Ljava/lang/String;)Z",bully_j_nvutil},
  {"com/nvidia/devtech/NvUtil","getParameter","(Ljava/lang/String;)Ljava/lang/String;",bully_j_nvutil},
  {"com/wardrumstudios/utils/WarGamepad","GetGamepadAxis","(II)F",bully_j_gamepad},
  {"com/wardrumstudios/utils/WarGamepad","GetGamepadButtons","(I)I",bully_j_gamepad},
  {"com/wardrumstudios/utils/WarGamepad","GetGamepadType","(I)I",bully_j_gamepad},
  {"com/wardrumstudios/utils/WarGamepad","GetGamepadTrack","(III)I",bully_j_gamepad},
  {"com/rockstargames/hal/ContainerLayout","setBounds","(IIII)V",bully_j_hal_layout},
  {"com/rockstargames/hal/ContainerLayout","setTransform","(FFFFFF)V",bully_j_hal_layout},
  {"com/rockstargames/hal/ContainerLayout","setClipChildren","(Z)V",bully_j_hal_layout},
  {"com/rockstargames/hal/ContainerLayout","setBackgroundColor","(I)V",bully_j_hal_layout},
  {"com/rockstargames/hal/ContainerLayout","invalidate","()V",bully_j_hal_layout},
  {"com/rockstargames/hal/ContainerLayout","updateLayoutParams","()V",bully_j_hal_layout},
  {"com/rockstargames/hal/ContainerLayout","getLayoutParams","()Landroid/view/ViewGroup$LayoutParams;",bully_j_hal_layout},
  {"com/rockstargames/hal/ContainerLayout","getWidth","()I",bully_j_hal_layout},
  {"com/rockstargames/hal/ContainerLayout","getHeight","()I",bully_j_hal_layout},
  {"com/rockstargames/hal/ActivityWrapper","getLayout","()Landroid/view/ViewGroup;",bully_j_hal_context},
  {"com/rockstargames/hal/TextureAtlas","setParameters","(Ljava/lang/String;IF)V",bully_j_atlas},
  {"com/rockstargames/hal/TextureAtlas","getBitmap","()Landroid/graphics/Bitmap;",bully_j_atlas},
  {"com/rockstargames/hal/TextureAtlas","loadImage","()Landroid/graphics/Bitmap;",bully_j_atlas},
  {"com/rockstargames/hal/TextureAtlas","loadImage","(Z)Landroid/graphics/Bitmap;",bully_j_atlas},
  {"com/rockstargames/hal/TextureAtlasCache","get","(Ljava/lang/Object;)Ljava/lang/Object;",bully_j_atlas},
  {"com/rockstargames/hal/TextureAtlasCache","evictAll","()V",bully_j_atlas},
  {"android/graphics/Bitmap","getWidth","()I",bully_j_bitmap},
  {"android/graphics/Bitmap","getHeight","()I",bully_j_bitmap},
  {"android/graphics/Bitmap","getByteCount","()I",bully_j_bitmap},
  {"com/rockstargames/hal/ActivityWrapper","getTextureAtlasCache","()Lcom/rockstargames/hal/TextureAtlasCache;",bully_j_hal_context},
  {"com/rockstargames/hal/andSecureData","Init","(Landroid/content/Context;)V",bully_j_hal_prefs},
  {"com/rockstargames/hal/andSecureData","Save","()V",bully_j_hal_prefs},
  {"com/rockstargames/hal/andSecureData","GetBool","(Ljava/lang/String;)Z",bully_j_hal_prefs},
  {"com/rockstargames/hal/andSecureData","GetInt","(Ljava/lang/String;)I",bully_j_hal_prefs},
  {"com/rockstargames/hal/andSecureData","GetFloat","(Ljava/lang/String;)F",bully_j_hal_prefs},
  {"com/rockstargames/hal/andSecureData","GetString","(Ljava/lang/String;)Ljava/lang/String;",bully_j_hal_prefs},
  {"com/rockstargames/hal/andSecureData","SetBool","(Ljava/lang/String;Z)V",bully_j_hal_prefs},
  {"com/rockstargames/hal/andSecureData","SetInt","(Ljava/lang/String;I)V",bully_j_hal_prefs},
  {"com/rockstargames/hal/andSecureData","SetFloat","(Ljava/lang/String;F)V",bully_j_hal_prefs},
  {"com/rockstargames/hal/andSecureData","SetString","(Ljava/lang/String;Ljava/lang/String;)V",bully_j_hal_prefs},
  {"com/rockstargames/hal/ActivityWrapper","getInstance","()Lcom/rockstargames/hal/ActivityWrapper;",bully_j_hal_context},
  {"com/rockstargames/hal/ActivityWrapper","getActivity","()Landroid/app/Activity;",bully_j_hal_context},
  {"com/rockstargames/hal/ActivityWrapper","getApplicationContext","()Landroid/content/Context;",bully_j_hal_context},
  {"com/rockstargames/hal/ActivityWrapper","getVersion","()Ljava/lang/String;",bully_j_hal_context},
  {"com/nvidia/devtech/NvEventQueueActivity","getSupportPauseResume","()Z",bully_j_activity_gl},
  {"com/wardrumstudios/utils/WarMedia","ServiceAppCommand","(Ljava/lang/String;Ljava/lang/String;)Z",bully_j_service_command},
  {"com/rockstargames/bully/bully","ServiceAppCommand","(Ljava/lang/String;Ljava/lang/String;)Z",bully_j_service_command},
  {"com/wardrumstudios/utils/WarMedia","FileGetArchiveName","(I)Ljava/lang/String;",bully_j_archive_name},
  {"com/wardrumstudios/utils/WarMedia","GetGameBaseDirectory","()Ljava/lang/String;",bully_j_game_base_dir},
  {"com/wardrumstudios/utils/WarMedia","GetPackageName","(Ljava/lang/String;)Ljava/lang/String;",bully_j_get_package_name},
  {"com/nvidia/devtech/NvEventQueueActivity","InitEGLAndGLES2","(I)Z",bully_j_activity_gl},
  {"com/nvidia/devtech/NvEventQueueActivity","initEGL","(II)Z",bully_j_activity_gl},
  {"com/nvidia/devtech/NvEventQueueActivity","createEGLSurface","(Landroid/view/SurfaceHolder;)Z",bully_j_activity_gl},
  {"com/nvidia/devtech/NvEventQueueActivity","makeCurrent","()Z",bully_j_activity_gl},
  {"com/nvidia/devtech/NvEventQueueActivity","unMakeCurrent","()Z",bully_j_activity_gl},
  {"com/nvidia/devtech/NvEventQueueActivity","swapBuffers","()Z",bully_j_activity_gl},
  {"com/nvidia/devtech/NvEventQueueActivity","getSurfaceWidth","()I",bully_j_activity_gl},
  {"com/nvidia/devtech/NvEventQueueActivity","getSurfaceHeight","()I",bully_j_activity_gl},
  {"com/nvidia/devtech/NvEventQueueActivity","GetDepthBits","()I",bully_j_activity_gl},
  {"com/nvidia/devtech/NvEventQueueActivity","destroyEGLSurface","()V",bully_j_activity_gl},
  {"com/nvidia/devtech/NvEventQueueActivity","cleanupEGL","()V",bully_j_activity_gl},
  {"android/app/Activity","setContentView","(Landroid/view/View;)V",bully_j_content_view},
  {"android/view/SurfaceView","getHolder","()Landroid/view/SurfaceHolder;",bully_j_surface_holder},
  {"javax/microedition/khronos/egl/EGL10","eglChooseConfig","(Ljavax/microedition/khronos/egl/EGLDisplay;[I[Ljavax/microedition/khronos/egl/EGLConfig;I[I)Z",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglCreateContext","(Ljavax/microedition/khronos/egl/EGLDisplay;Ljavax/microedition/khronos/egl/EGLConfig;Ljavax/microedition/khronos/egl/EGLContext;[I)Ljavax/microedition/khronos/egl/EGLContext;",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglCreateWindowSurface","(Ljavax/microedition/khronos/egl/EGLDisplay;Ljavax/microedition/khronos/egl/EGLConfig;Ljava/lang/Object;[I)Ljavax/microedition/khronos/egl/EGLSurface;",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglDestroyContext","(Ljavax/microedition/khronos/egl/EGLDisplay;Ljavax/microedition/khronos/egl/EGLContext;)Z",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglDestroySurface","(Ljavax/microedition/khronos/egl/EGLDisplay;Ljavax/microedition/khronos/egl/EGLSurface;)Z",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglGetConfigAttrib","(Ljavax/microedition/khronos/egl/EGLDisplay;Ljavax/microedition/khronos/egl/EGLConfig;I[I)Z",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglGetDisplay","(Ljava/lang/Object;)Ljavax/microedition/khronos/egl/EGLDisplay;",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglGetError","()I",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglInitialize","(Ljavax/microedition/khronos/egl/EGLDisplay;[I)Z",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglMakeCurrent","(Ljavax/microedition/khronos/egl/EGLDisplay;Ljavax/microedition/khronos/egl/EGLSurface;Ljavax/microedition/khronos/egl/EGLSurface;Ljavax/microedition/khronos/egl/EGLContext;)Z",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglQuerySurface","(Ljavax/microedition/khronos/egl/EGLDisplay;Ljavax/microedition/khronos/egl/EGLSurface;I[I)Z",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglSwapBuffers","(Ljavax/microedition/khronos/egl/EGLDisplay;Ljavax/microedition/khronos/egl/EGLSurface;)Z",bully_j_egl},
  {"javax/microedition/khronos/egl/EGL10","eglTerminate","(Ljavax/microedition/khronos/egl/EGLDisplay;)Z",bully_j_egl},
  {"javax/microedition/khronos/egl/EGLContext","getEGL","()Ljavax/microedition/khronos/egl/EGL;",bully_j_egl},
  {"javax/microedition/khronos/egl/EGLContext","getGL","()Ljavax/microedition/khronos/opengles/GL;",bully_j_egl},
  {"javax/microedition/khronos/opengles/GL11","glGetString","(I)Ljava/lang/String;",bully_j_egl},
  {"android/content/Context","getSystemService","(Ljava/lang/String;)Ljava/lang/Object;",bully_j_window_manager},
  {"android/app/Activity","getWindowManager","()Landroid/view/WindowManager;",bully_j_window_manager},
  {"android/app/Activity","getWindow","()Landroid/view/Window;",bully_j_window},
  {"android/view/WindowManager","getDefaultDisplay","()Landroid/view/Display;",bully_j_display},
  {"android/view/Display","getWidth","()I",bully_j_display_dimension},
  {"android/view/Display","getHeight","()I",bully_j_display_dimension},
  {"android/view/Display","getSize","(Landroid/graphics/Point;)V",bully_j_display_size},
  {"android/view/Display","getRealSize","(Landroid/graphics/Point;)V",bully_j_display_size},
  {"android/view/Display","getMetrics","(Landroid/util/DisplayMetrics;)V",bully_j_display_size},
  {"android/view/Display","getRealMetrics","(Landroid/util/DisplayMetrics;)V",bully_j_display_size},
  {"android/content/pm/PackageManager","getPackageInfo","(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;",bully_j_package_info},
  {"android/content/Context","getApplicationInfo","()Landroid/content/pm/ApplicationInfo;",bully_j_application_info},
  {"android/content/Context","getPackageCodePath","()Ljava/lang/String;",bully_j_package_path},
  {"android/content/Context","getPackageResourcePath","()Ljava/lang/String;",bully_j_package_path},
  {"android/content/Context","getPackageManager","()Landroid/content/pm/PackageManager;",bully_j_package_manager},
  {"android/content/Context","getApplicationContext","()Landroid/content/Context;",bully_j_application_context},
  {"android/content/pm/PackageManager","getApplicationInfo","(Ljava/lang/String;I)Landroid/content/pm/ApplicationInfo;",bully_j_application_info},
  {"java/io/File","<init>","(Ljava/lang/String;)V",bully_j_file_ctor},
  {"java/io/File","<init>","(Ljava/lang/String;Ljava/lang/String;)V",bully_j_file_ctor},
  {"java/io/File","<init>","(Ljava/io/File;Ljava/lang/String;)V",bully_j_file_ctor},
  {"java/io/File","getName","()Ljava/lang/String;",bully_j_file_name},
  {"java/io/File","getParentFile","()Ljava/io/File;",bully_j_file_parent},
  {"java/io/File","getAbsoluteFile","()Ljava/io/File;",bully_j_file_absolute},
  {"java/io/File","list","()[Ljava/lang/String;",bully_j_file_list},
  {"java/io/File","listFiles","()[Ljava/io/File;",bully_j_file_list},
  {"java/io/File","mkdir","()Z",bully_j_file_mkdir},
  {"java/io/File","mkdirs","()Z",bully_j_file_mkdir},
  {"java/io/File","toString","()Ljava/lang/String;",file_path},
  {"android/content/res/AssetManager","open","(Ljava/lang/String;)Ljava/io/InputStream;",bully_j_open_asset},
  {"android/content/res/AssetManager$AssetInputStream","read","()I",bully_j_stream_read},
  {"android/content/res/AssetManager$AssetInputStream","read","([B)I",bully_j_stream_read},
  {"android/content/res/AssetManager$AssetInputStream","read","([BII)I",bully_j_stream_read},
  {"android/content/res/AssetManager$AssetInputStream","available","()I",bully_j_stream_available},
  {"android/content/res/AssetManager$AssetInputStream","close","()V",bully_j_stream_close},
  {"android/content/res/AssetManager$AssetInputStream","skip","(J)J",bully_j_stream_skip},
  {"android/content/res/AssetManager$AssetInputStream","mark","(I)V",bully_j_stream_mark},
  {"android/content/res/AssetManager$AssetInputStream","reset","()V",bully_j_stream_reset},
  {"android/content/res/AssetManager$AssetInputStream","markSupported","()Z",bully_j_stream_mark_supported},
  {"java/io/File","exists","()Z",file_stat},
  {"java/io/File","isDirectory","()Z",file_stat},
  {"java/io/File","isFile","()Z",file_stat},
  {"java/io/File","length","()J",file_stat},
  {"java/io/File","lastModified","()J",file_stat},
  {"java/io/File","canRead","()Z",file_stat},

  {"android/content/Context","getAssets","()Landroid/content/res/AssetManager;",assets},
  {"android/content/Context","getPackageName","()Ljava/lang/String;",package_name},
  {"android/content/Context","getFilesDir","()Ljava/io/File;",files_dir},
  {"android/content/Context","getObbDir","()Ljava/io/File;",obb_dir},
  {"android/content/Context","getCacheDir","()Ljava/io/File;",cache_dir},
  {"android/content/Context","getExternalFilesDir","(Ljava/lang/String;)Ljava/io/File;",external_dir},
  {"java/io/File","getAbsolutePath","()Ljava/lang/String;",bully_j_file_absolute},
  {"java/io/File","getPath","()Ljava/lang/String;",file_path},
  {0}
};
const JFieldDef jni_field_defs[]={
  {"android/view/KeyEvent","KEYCODE_0",NULL,7,NULL},
  {"android/view/KeyEvent","KEYCODE_1",NULL,8,NULL},
  {"android/view/KeyEvent","KEYCODE_2",NULL,9,NULL},
  {"android/view/KeyEvent","KEYCODE_3",NULL,10,NULL},
  {"android/view/KeyEvent","KEYCODE_4",NULL,11,NULL},
  {"android/view/KeyEvent","KEYCODE_5",NULL,12,NULL},
  {"android/view/KeyEvent","KEYCODE_6",NULL,13,NULL},
  {"android/view/KeyEvent","KEYCODE_7",NULL,14,NULL},
  {"android/view/KeyEvent","KEYCODE_8",NULL,15,NULL},
  {"android/view/KeyEvent","KEYCODE_9",NULL,16,NULL},
  {"android/view/KeyEvent","KEYCODE_BACK",NULL,4,NULL},
  {"android/view/KeyEvent","KEYCODE_TAB",NULL,61,NULL},
  {"android/view/KeyEvent","KEYCODE_ENTER",NULL,66,NULL},
  {"android/view/KeyEvent","KEYCODE_MENU",NULL,82,NULL},
  {"android/view/KeyEvent","KEYCODE_SPACE",NULL,62,NULL},
  {"android/view/KeyEvent","KEYCODE_ENDCALL",NULL,6,NULL},
  {"android/view/KeyEvent","KEYCODE_HOME",NULL,3,NULL},
  {"android/view/KeyEvent","KEYCODE_DPAD_LEFT",NULL,21,NULL},
  {"android/view/KeyEvent","KEYCODE_DPAD_UP",NULL,19,NULL},
  {"android/view/KeyEvent","KEYCODE_DPAD_RIGHT",NULL,22,NULL},
  {"android/view/KeyEvent","KEYCODE_DPAD_DOWN",NULL,20,NULL},
  {"android/view/KeyEvent","KEYCODE_DPAD_CENTER",NULL,23,NULL},
  {"android/view/KeyEvent","KEYCODE_DEL",NULL,67,NULL},
  {"android/view/KeyEvent","KEYCODE_STAR",NULL,17,NULL},
  {"android/view/KeyEvent","KEYCODE_PLUS",NULL,81,NULL},
  {"android/view/KeyEvent","KEYCODE_MINUS",NULL,69,NULL},
  {"android/view/KeyEvent","KEYCODE_NUM",NULL,78,NULL},
  {"android/view/KeyEvent","KEYCODE_ALT_LEFT",NULL,57,NULL},
  {"android/view/KeyEvent","KEYCODE_ALT_RIGHT",NULL,58,NULL},
  {"android/view/KeyEvent","KEYCODE_SHIFT_LEFT",NULL,59,NULL},
  {"android/view/KeyEvent","KEYCODE_SHIFT_RIGHT",NULL,60,NULL},
  {"android/view/KeyEvent","KEYCODE_APOSTROPHE",NULL,75,NULL},
  {"android/view/KeyEvent","KEYCODE_SEMICOLON",NULL,74,NULL},
  {"android/view/KeyEvent","KEYCODE_EQUALS",NULL,70,NULL},
  {"android/view/KeyEvent","KEYCODE_COMMA",NULL,55,NULL},
  {"android/view/KeyEvent","KEYCODE_PERIOD",NULL,56,NULL},
  {"android/view/KeyEvent","KEYCODE_SLASH",NULL,76,NULL},
  {"android/view/KeyEvent","KEYCODE_GRAVE",NULL,68,NULL},
  {"android/view/KeyEvent","KEYCODE_LEFT_BRACKET",NULL,71,NULL},
  {"android/view/KeyEvent","KEYCODE_BACKSLASH",NULL,73,NULL},
  {"android/view/KeyEvent","KEYCODE_RIGHT_BRACKET",NULL,72,NULL},
  {"android/view/KeyEvent","KEYCODE_CAPS_LOCK",NULL,115,NULL},
  {"android/view/KeyEvent","KEYCODE_AT",NULL,77,NULL},
  {"android/view/KeyEvent","KEYCODE_BACKSPACE",NULL,67,NULL},
  {"android/view/KeyEvent","KEYCODE_A",NULL,29,NULL},
  {"android/view/KeyEvent","KEYCODE_B",NULL,30,NULL},
  {"android/view/KeyEvent","KEYCODE_C",NULL,31,NULL},
  {"android/view/KeyEvent","KEYCODE_D",NULL,32,NULL},
  {"android/view/KeyEvent","KEYCODE_E",NULL,33,NULL},
  {"android/view/KeyEvent","KEYCODE_F",NULL,34,NULL},
  {"android/view/KeyEvent","KEYCODE_G",NULL,35,NULL},
  {"android/view/KeyEvent","KEYCODE_H",NULL,36,NULL},
  {"android/view/KeyEvent","KEYCODE_I",NULL,37,NULL},
  {"android/view/KeyEvent","KEYCODE_J",NULL,38,NULL},
  {"android/view/KeyEvent","KEYCODE_K",NULL,39,NULL},
  {"android/view/KeyEvent","KEYCODE_L",NULL,40,NULL},
  {"android/view/KeyEvent","KEYCODE_M",NULL,41,NULL},
  {"android/view/KeyEvent","KEYCODE_N",NULL,42,NULL},
  {"android/view/KeyEvent","KEYCODE_O",NULL,43,NULL},
  {"android/view/KeyEvent","KEYCODE_P",NULL,44,NULL},
  {"android/view/KeyEvent","KEYCODE_Q",NULL,45,NULL},
  {"android/view/KeyEvent","KEYCODE_R",NULL,46,NULL},
  {"android/view/KeyEvent","KEYCODE_S",NULL,47,NULL},
  {"android/view/KeyEvent","KEYCODE_T",NULL,48,NULL},
  {"android/view/KeyEvent","KEYCODE_U",NULL,49,NULL},
  {"android/view/KeyEvent","KEYCODE_V",NULL,50,NULL},
  {"android/view/KeyEvent","KEYCODE_W",NULL,51,NULL},
  {"android/view/KeyEvent","KEYCODE_X",NULL,52,NULL},
  {"android/view/KeyEvent","KEYCODE_Y",NULL,53,NULL},
  {"android/view/KeyEvent","KEYCODE_Z",NULL,54,NULL},
  {"javax/microedition/khronos/egl/EGL10","EGL_DEFAULT_DISPLAY",bully_j_egl_constant,0,NULL},
  {"javax/microedition/khronos/egl/EGL10","EGL_NO_DISPLAY",bully_j_egl_constant,0,NULL},
  {"javax/microedition/khronos/egl/EGL10","EGL_NO_CONTEXT",bully_j_egl_constant,0,NULL},
  {"javax/microedition/khronos/egl/EGL10","EGL_NO_SURFACE",bully_j_egl_constant,0,NULL},
  {0}
};
const char *const jni_class_supers[][2]={
  {"com/rockstargames/hal/andScreen","com/rockstargames/hal/andView"},
  {"com/rockstargames/hal/andScrollView","com/rockstargames/hal/andView"},
  {"com/rockstargames/hal/andImageView","com/rockstargames/hal/andView"},
  {"com/rockstargames/hal/andLabel","com/rockstargames/hal/andView"},
  {"com/rockstargames/hal/andTextInput","com/rockstargames/hal/andLabel"},
  {"com/rockstargames/hal/andButton","com/rockstargames/hal/andLabel"},
  {"com/rockstargames/hal/andDropDownList","com/rockstargames/hal/andView"},
  {"com/rockstargames/hal/andSpinner","com/rockstargames/hal/andView"},
  {"com/rockstargames/hal/ContainerLayout","android/widget/AbsoluteLayout"},
  {"android/widget/AbsoluteLayout","android/view/ViewGroup"},
  {"android/view/ViewGroup","android/view/View"},
  {"android/widget/AbsoluteLayout$LayoutParams","android/view/ViewGroup$LayoutParams"},
  {"com/nvidia/devtech/NvEventQueueActivity$gSurfaceView","android/view/SurfaceView"},
  {"android/view/SurfaceView","android/view/View"},
  {"javax/microedition/khronos/egl/EGL10","javax/microedition/khronos/egl/EGL"},
  {"javax/microedition/khronos/opengles/GL11","javax/microedition/khronos/opengles/GL10"},
  {"javax/microedition/khronos/opengles/GL10","javax/microedition/khronos/opengles/GL"},
  {"android/app/Application","android/content/ContextWrapper"},
  {"android/content/pm/ApplicationInfo","android/content/pm/PackageItemInfo"},
  {"android/content/res/AssetManager$AssetInputStream","java/io/InputStream"},
  {"com/rockstargames/bully/bully","com/rockstargames/bully/bully_base"},
  {"com/rockstargames/bully/bully_base","com/wardrumstudios/WarEngine"},
  {"com/wardrumstudios/WarEngine","com/wardrumstudios/utils/WarMedia"},
  {"com/wardrumstudios/utils/WarMedia","com/wardrumstudios/utils/WarGamepad"},
  {"com/wardrumstudios/utils/WarGamepad","com/wardrumstudios/utils/WarBilling"},
  {"com/wardrumstudios/utils/WarBilling","com/wardrumstudios/utils/WarBase"},
  {"com/wardrumstudios/utils/WarBase","com/nvidia/devtech/NvEventQueueActivity"},
  {"com/nvidia/devtech/NvEventQueueActivity","android/app/Activity"},
  {"android/app/Activity","android/view/ContextThemeWrapper"},
  {"android/view/ContextThemeWrapper","android/content/ContextWrapper"},
  {"android/content/ContextWrapper","android/content/Context"},
  {0}
};
const char *const jni_missing_classes[]={0};
void dcr_config_load(void) {
  static const CfgOpt opts[]={
    CFG_ROW_RESOLUTION("720",CFG_HELP_RESOLUTION),
    {"performance","boost_cpu_when_loading","false","Keep stock CPU clocks.",CFG_BOOL,NULL,NULL,0,0,0,0},
    CFG_ROW_LOG_JNI(CFG_HELP_LOG_JNI,NULL)
  };
  static const CfgTable table={.opts=opts,.nopts=CFG_COUNT(opts),.version=1};
  rt_config_load(&table);
}
uint64_t dcr_boot_frames(void) {return 0;}
