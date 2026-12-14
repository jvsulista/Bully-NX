/* Bionic ARM32 rounding ABI: mode is the two-bit FPSCR rounding field,
 * not the host libc's constants. See AOSP libm/include/arm/fenv.h,
 * revision 5d0ad38c72951ef180742efb27933ecd6e9d9593. */
#include <stdint.h>
int b_fegetround(void) {
  uint32_t fpscr;
  __asm__ volatile("vmrs %0, fpscr" : "=r"(fpscr));
  return (int)((fpscr >> 22) & 3u);
}
int b_fesetround(int mode) {
  if(mode<0 || mode>3) return -1;
  uint32_t fpscr;
  __asm__ volatile("vmrs %0, fpscr" : "=r"(fpscr));
  fpscr=(fpscr & ~(3u<<22)) | ((uint32_t)mode<<22);
  __asm__ volatile("vmsr fpscr, %0" :: "r"(fpscr) : "memory");
  return b_fegetround()==mode ? 0 : -1;
}
