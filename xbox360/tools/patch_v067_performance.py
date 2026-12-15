#!/usr/bin/env python3
"""Apply the V0.67 performance/texture changes to the pinned Switch SDK."""
import argparse
from pathlib import Path

def once(s, a, b):
    if s.count(a) != 1:
        raise ValueError("unexpected SDK anchor: "+a[:80])
    return s.replace(a,b,1)

def apply(sdk):
    cp=sdk/"src/graphics/command_processor.cpp"
    io=sdk/"src/filesystem/devices/host_path_file.cpp"
    tex=sdk/"src/x360/deko/texturas.cpp"
    s=once(cp.read_text(),"#include <algorithm>","#include <algorithm>\n#include <atomic>")
    s=once(s,'''      if (!draw_succeeded) {
        auto vgt_output_path_cntl''','''      if (!draw_succeeded) {
        // Keep the first diagnostics and a running count, but don't flood SD
        // logging for every rejected draw. The draw remains rejected.
        static std::atomic<uint64_t> rejected_draws{0};
        const uint64_t rejected = rejected_draws.fetch_add(1, std::memory_order_relaxed) + 1;
        if (rejected <= 16 || (rejected % 1024) == 0) {
        auto vgt_output_path_cntl''')
    s=once(s,'''            uint32_t(rb_modecontrol.edram_mode));
      }
''','''            uint32_t(rb_modecontrol.edram_mode));
        if (rejected > 16) REXGPU_ERROR("Total rejected backend draws: {}", rejected);
        }
      }
''')
    i=io.read_text()
    for old,new in [("nfsmw_io_ventana_kb, 256","nfsmw_io_ventana_kb, 512"),("nfsmw_io_ventanas_max, 16","nfsmw_io_ventanas_max, 64"),("nfsmw_io_rangos_min_kb, 256","nfsmw_io_rangos_min_kb, 64")]:
        i=once(i,old,new)
    t=once(tex.read_text(),"// The original untiling, block by block",'''// Xenos 5_6_5 stores R in bits 0..4, G in 5..10, B in 11..15.
void ExpandirRgb565(const uint8_t* origen, size_t texeles, uint8_t* rgba) {
  for (size_t i = 0; i < texeles; ++i) {
    uint16_t v;
    std::memcpy(&v, origen + i * 2, 2);
    const unsigned r = v & 31, g = (v >> 5) & 63, b = v >> 11;
    rgba[i*4] = uint8_t((r*255 + 15)/31);
    rgba[i*4+1] = uint8_t((g*255 + 31)/63);
    rgba[i*4+2] = uint8_t((b*255 + 15)/31);
    rgba[i*4+3] = 255;
  }
}

// The original untiling, block by block''')
    t=once(t,"    case 15:  // k_4_4_4_4",'''    case 4:  // k_5_6_5, expand to RGBA8 with guest bit order
      f = {DkImageFormat_RGBA8_Unorm, 1, 2, 2, kSwizzleRGBA, false, true};
      return true;
    case 15:  // k_4_4_4_4''')
    t=once(t,'''        ExpandirRgba4(temporal_.data() + desplazamiento_nivel[n] + bytes_capa_nivel[n] * c, por_capa,
                      texeles.data() + desplazamiento_rgba[n] + por_capa * 4 * c);''','''        auto expandir = formato == 4 ? ExpandirRgb565 : ExpandirRgba4;
        expandir(temporal_.data() + desplazamiento_nivel[n] + bytes_capa_nivel[n] * c, por_capa,
                 texeles.data() + desplazamiento_rgba[n] + por_capa * 4 * c);''')
    for p,content in [(cp,s),(io,i),(tex,t)]:
        p.write_text(content)

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("sdk",type=Path)
    apply(p.parse_args().sdk)
