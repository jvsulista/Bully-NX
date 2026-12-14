/* Read-only hardware and game-input probe; does not run the engine. */
#include <switch.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "dcr_setup.h"
#include "jni.h"
#include "bully_assets.h"
#include "bully_stage.h"
int b_fegetround(void);
int b_fesetround(int mode);

#define ROOT "sdmc:/switch/Bully-NX/"
static FILE *report;
#define SAY(...) do { printf(__VA_ARGS__); if (report) { fprintf(report, __VA_ARGS__); fflush(report); } } while (0)
static void probe_apk(void) {
  mz_zip_archive z={0};
  if (!mz_zip_reader_init_file(&z,ROOT "game.apk",0)) {
    SAY("APK: missing/unreadable (game.apk)\n"); return;
  }
  static const char *names[]={
    "libBully.so","libplugin_fastman92limitAdjuster_ANDROID_ARM32.so","libcleo.so",
    "libFastman92pluginLoader_ANDROID_ARM32.so","libImmEmulatorJ.so"
  };
  unsigned passed=0;
  for(unsigned k=0;k<sizeof names/sizeof names[0];k++) {
    char name[160];
    snprintf(name,sizeof name,"lib/armeabi-v7a/%s",names[k]);
    int i=mz_zip_reader_locate_file(&z,name,NULL,MZ_ZIP_FLAG_CASE_SENSITIVE);
    mz_zip_archive_file_stat st;
    if(i<0 || !mz_zip_reader_file_stat(&z,(mz_uint)i,&st) || st.m_uncomp_size>64u*1024u*1024u) {
      SAY("%s: missing or too large\n",names[k]); continue;
    }
    size_t n=0;
    unsigned char *p=mz_zip_reader_extract_to_heap(&z,(mz_uint)i,&n,0);
    size_t span=0;
    unsigned loads=0;
    int ok=p && n==st.m_uncomp_size && bully_stage_verify(p,n,&span,&loads)==0;
    SAY("%s: %s (%u LOAD; %u bytes)\n",names[k],ok?"RW staging PASS":"FAIL",loads,(unsigned)span);
    if(ok) passed++;
    if(p) mz_free(p);
  }
  SAY("Modules staged and verified: %u/5\n",passed);
  mz_zip_reader_end(&z);
}
static void probe_obb(const char *path, uint64_t expected) {
  struct stat st;
  if (stat(path,&st)!=0) SAY("OBB missing: %s\n",path);
  else SAY("OBB size: %s (%s)\n",path,(uint64_t)st.st_size==expected?"PASS":"MISMATCH");
}
int main(void) {
  consoleInit(NULL);
  mkdir(ROOT,0777);
  report=fopen(ROOT "diagnostic.log","w");
  SAY("Bully-NX V0.60 diagnostic\nARM32 pointers: %u bits\n",(unsigned)(sizeof(void*)*8));
  probe_apk();
  int old=b_fegetround(), fok=1;
  for(int i=0;i<4;i++) if(b_fesetround(i)!=0 || b_fegetround()!=i) fok=0;
  if(b_fesetround(old)!=0 || b_fegetround()!=old) fok=0;
  SAY("ARM floating-point rounding: %s\n",fok?"PASS":"FAIL");
  probe_obb(ROOT "main.11.com.rockstargames.bully.obb",1783419053ull);
  probe_obb(ROOT "patch.11.com.rockstargames.bully.obb",1163184843ull);
  jni_init();
  JObj *s=jni_str("Bully-NX");
  int ok=s && !strcmp(jni_utf(s),"Bully-NX");
  if (s) jni_release(s);
  SAY("JNI string roundtrip: %s\n",ok?"PASS":"FAIL");
  void *asset=bully_asset_open_apk(ROOT "game.apk","xml/app_data.xml",0);
  unsigned char b[16];
  int aok=asset && b_AAsset_getLength(asset)>0 && b_AAsset_read(asset,b,sizeof b)==sizeof b && b_AAsset_seek(asset,0,SEEK_SET)==0;
  if (asset) b_AAsset_close(asset);
  SAY("APK AssetManager read/seek: %s\n",aok?"PASS":"FAIL (missing APK or invalid asset)");
  SAY("No game code executed. OBB CRC not checked here.\n");
  SAY("Press A to test input; PLUS to exit.\n");
  padConfigureInput(1,HidNpadStyleSet_NpadStandard);
  PadState pad;
  padInitializeDefault(&pad);
  while(appletMainLoop()) {
    padUpdate(&pad);
    u64 down=padGetButtonsDown(&pad);
    if(down & HidNpadButton_Plus) break;
    if(down & HidNpadButton_A) SAY("A button: PASS\n");
    consoleUpdate(NULL);
  }
  if(report) fclose(report);
  consoleExit(NULL);
  return 0;
}
