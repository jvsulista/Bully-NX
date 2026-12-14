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

#define ROOT "sdmc:/switch/Bully-NX/"
static FILE *report;
#define SAY(...) do { printf(__VA_ARGS__); if (report) { fprintf(report, __VA_ARGS__); fflush(report); } } while (0)
static uint16_t le16(const unsigned char *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static uint32_t le32(const unsigned char *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static int probe_elf(const unsigned char *p, size_t n) {
  if (n < 52 || memcmp(p,"\177ELF\001\001",6) || le16(p+16)!=3 || le16(p+18)!=40) return 0;
  uint32_t off=le32(p+28);
  unsigned count=le16(p+44), stride=le16(p+42), loads=0;
  if (stride!=32 || count==0 || count>16 || (uint64_t)off+(uint64_t)count*stride>n) return 0;
  for (unsigned i=0;i<count;i++) {
    const unsigned char *s=p+off+i*stride;
    if (le32(s)!=1) continue;
    loads++;
    uint32_t f=le32(s+4), v=le32(s+8), fs=le32(s+16), ms=le32(s+20);
    if (loads>8 || fs>ms || (uint64_t)f+fs>n || (uint64_t)v+ms>64u*1024u*1024u) return 0;
  }
  SAY("ELF ARM32, PT_LOAD=%u\n",loads);
  return loads>0;
}
static void probe_apk(void) {
  mz_zip_archive z={0};
  if (!mz_zip_reader_init_file(&z,ROOT "game.apk",0)) {
    SAY("APK: missing/unreadable (game.apk)\n"); return;
  }
  const char *name="lib/armeabi-v7a/libBully.so";
  int i=mz_zip_reader_locate_file(&z,name,NULL,0);
  mz_zip_archive_file_stat st;
  if (i<0 || !mz_zip_reader_file_stat(&z,(mz_uint)i,&st) || st.m_uncomp_size>64u*1024u*1024u) {
    SAY("APK: engine absent or too large\n"); mz_zip_reader_end(&z); return;
  }
  size_t n=0;
  unsigned char *p=mz_zip_reader_extract_to_heap(&z,(mz_uint)i,&n,0);
  if (p && n==st.m_uncomp_size && probe_elf(p,n)) SAY("APK engine: static probe PASS\n");
  else SAY("APK engine: static probe FAIL\n");
  if (p) mz_free(p);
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
  SAY("Bully-NX V0.50 diagnostic\nARM32 pointers: %u bits\n",(unsigned)(sizeof(void*)*8));
  probe_apk();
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
