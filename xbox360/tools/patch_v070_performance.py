#!/usr/bin/env python3
"""Apply the V0.70 logging, range-profiling and APM guards to the pinned SDK."""
import argparse
from pathlib import Path

def once(s, a, b):
    if s.count(a) != 1:
        raise ValueError("unexpected source anchor: " + a[:80])
    return s.replace(a, b, 1)

def apply(sdk):
    xgi = sdk / "src/kernel/xam/apps/xgi_app.cpp"
    io = sdk / "src/kernel/xboxkrnl/xboxkrnl_io.cpp"
    apm = sdk / "src/ui/switch_apm.cpp"
    x = once(xgi.read_text(), "#include <rex/kernel/xam/apps/xgi_app.h>",
             "#include <atomic>\n#include <rex/kernel/xam/apps/xgi_app.h>")
    x = once(x, '''      REXKRNL_DEBUG("XGIUserSetPropertyEx({:08X}, {:08X}, {}, {:08X})", user_index, property_id,
                    value_size, value_ptr);''', '''      // Bully updates this property repeatedly during gameplay. Preserve the
      // return value and buffer accesses; bound only the diagnostic I/O.
      static std::atomic<uint32_t> property_calls{0};
      const uint32_t call = property_calls.fetch_add(1, std::memory_order_relaxed) + 1;
      if (call <= 8 || (call & 1023u) == 0) {
        REXKRNL_DEBUG("XGIUserSetPropertyEx({:08X}, {:08X}, {}, {:08X}) [calls={}]", user_index,
                      property_id, value_size, value_ptr, call);
      }''')
    i = once(io.read_text(), "  const bool releida = AnotarRango(ruta, desplazamiento, bytes);", '''  // Tiny cached metadata/audio reads dominate Bully's count. They still
  // contribute to the exact bytes/time/call counters above, but exclude them
  // from the optional range-history lock and hash table.
  const bool releida = bytes >= 1024 && AnotarRango(ruta, desplazamiento, bytes);''')
    i = once(i, "[io] rangos:", "[io] rangos (>=1 KiB):")
    a = apm.read_text()
    anchor = "  const bool hay_original = R_SUCCEEDED(apmGetPerformanceConfiguration(modo, &config_original));"
    a = once(a, anchor, anchor + '''
  if (!hay_original) {
    std::fprintf(stderr, "[apm] original profile unavailable; leaving clocks unchanged\\n");
    return;
  }''')
    anchor = "  const u32 objetivo_gpu_hz = u32(mhz) * 1000000u;"
    a = once(a, anchor, anchor + '''
  if (gpu0 + kMargenHz >= objetivo_gpu_hz) return;
''')
    a = once(a, "    if (c.mhz != mhz) {", '''    if (c.mhz != mhz || (c.emc == 1600 &&
        !g_permitir_ram_1600.load(std::memory_order_relaxed))) {''')
    for path, content in [(xgi, x), (io, i), (apm, a)]:
        path.write_text(content)

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("sdk", type=Path)
    apply(p.parse_args().sdk)
