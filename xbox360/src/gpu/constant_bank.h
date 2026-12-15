#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace x360port {
// Tracks all 256 vec4 registers exactly. The dirty interval is a half-open
// range of vec4 indices and accumulates until the renderer consumes it.
// Comparing actual register values also covers bulk/DMA register writes.
class ConstantBank {
 public:
  uint64_t Update(const uint32_t* regs, uint32_t* dirty) {
    if (!initialized_) {
      std::memcpy(snapshot_.data(), regs, sizeof(snapshot_));
      initialized_ = true;
      dirty[0] = 0;
      dirty[1] = 256;
      return ++generation_;
    }
    if (std::memcmp(snapshot_.data(), regs, sizeof(snapshot_)) == 0)
      return generation_;
    uint32_t first = 256, end = 0;
    for (uint32_t i = 0; i < 256; ++i) {
      if (std::memcmp(snapshot_.data() + i * 4, regs + i * 4, 16) != 0) {
        first = std::min(first, i);
        end = i + 1;
      }
    }
    std::memcpy(snapshot_.data(), regs, sizeof(snapshot_));
    dirty[0] = std::min(dirty[0], first);
    dirty[1] = std::max(dirty[1], end);
    return ++generation_;
  }
 private:
  std::array<uint32_t, 1024> snapshot_{};
  uint64_t generation_ = 0;
  bool initialized_ = false;
};
}
