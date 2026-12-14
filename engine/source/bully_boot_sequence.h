#ifndef BULLY_BOOT_SEQUENCE_H
#define BULLY_BOOT_SEQUENCE_H
/* Indices are the exact module inventory in port_game.c. */
enum {BULLY_FASTMAN=0,BULLY_IMM=1,BULLY_GAME=2,BULLY_LIMIT=3,BULLY_CLEO=4,BULLY_MODULE_COUNT=5};
typedef struct {
 int (*init_vm)(void *ctx);
 int (*map)(void *ctx,unsigned module,int defer);
 int (*construct)(void *ctx,unsigned module);
 int (*onload)(void *ctx,unsigned module);
} BullyBootOps;
/* Original APK explicitly loads ImmEmulatorJ then Bully. The latter's
 * original JNI_OnLoad delegates its constructor table and loads plugins. */
int bully_boot_sequence(const BullyBootOps *ops,void *ctx);
int bully_jni_version_supported(int version);
#endif
