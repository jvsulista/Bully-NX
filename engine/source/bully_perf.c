/* Measure actual presentation attempts; android32's hook does not expose
 * eglSwapBuffers result, so do not label these as confirmed rendered FPS.
 * No clock boosting or frame cap override. */
#include "dcr_time.h"
#include "util.h"
#include <stdint.h>
#include <switch.h>
static Mutex lock;
static uint64_t previous,elapsed,worst;
static unsigned count,over;
void port_gl_after_swap(uint32_t frame){
  (void)frame;
  uint64_t now=dcr_monotonic_ns();
  mutexLock(&lock);
  if(previous&&now>previous){
    uint64_t delta=now-previous;
    elapsed+=delta;
    if(delta>worst)worst=delta;
    if(delta>16666667ull)over++;
    if(++count==300){
      double avg_hz=elapsed?300.0e9/(double)elapsed:0;
      debugPrintf("[perf] swap attempts/s=%.2f; mean=%.2fms; worst=%.2fms; above 16.67ms=%u/300\n",
                 avg_hz,(double)elapsed/300.0e6,(double)worst/1e6,over);
      count=over=0;elapsed=worst=0;
    }
  }
  previous=now;
  mutexUnlock(&lock);
}
