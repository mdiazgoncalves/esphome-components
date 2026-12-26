// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <cstdint>

namespace esphome {
namespace ps16dz {

constexpr uint8_t FRAME_END = 0x1B;
constexpr size_t FRAME_CAPACITY = 128;

enum class FrameKind : uint8_t { INVALID, UPDATE, RESULT, SETTINGS_ENTER, SETTINGS_EXIT };

struct Frame {
  FrameKind kind{FrameKind::INVALID};
  bool has_switch{false};
  bool on{false};
  bool has_brightness{false};
  uint8_t brightness{0};
};

Frame parse_frame(const char *text);

// The terminator is not stored. Invalid or overlong frames are discarded
// through the next terminator; no truncated command is ever executed.
class FrameReader {
 public:
  bool feed(uint8_t byte, Frame &result);
  void reset();

 private:
  char buffer_[FRAME_CAPACITY]{};
  size_t used_{0};
  bool discarded_{false};
};

// The hardware accepts a physical percentage. Zero means no brightness
// information when received; power is carried separately in the switch field.
uint8_t physical_brightness(float fraction, uint8_t minimum, uint8_t maximum);
float logical_brightness(uint8_t physical, uint8_t maximum);

// Build a command without its UART terminator. Off never carries a brightness.
bool format_update(char *out, size_t capacity, uint64_t sequence, bool on, uint8_t brightness);

}  // namespace ps16dz
}  // namespace esphome
