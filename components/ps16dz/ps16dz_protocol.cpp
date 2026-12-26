// SPDX-License-Identifier: MIT
#include "ps16dz_protocol.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace esphome {
namespace ps16dz {
namespace {
struct Token {
  const char *data;
  size_t size;
};

bool equal(Token token, const char *literal) {
  return token.size == std::strlen(literal) &&
         std::memcmp(token.data, literal, token.size) == 0;
}

void skip_spaces(const char *&p) {
  while (*p == ' ' || *p == '\t') ++p;
}

bool quoted(const char *&p, Token &out) {
  if (*p != '"') return false;
  const char *start = ++p;
  while (*p != '\0' && *p != '"') {
    // The device does not use JSON escapes. Reject them rather than ambiguously parsing.
    if (*p == '\\') return false;
    ++p;
  }
  if (*p != '"') return false;
  out = {start, static_cast<size_t>(p - start)};
  ++p;
  return true;
}

bool value(const char *&p, Token &out) {
  if (*p == '"') return quoted(p, out);
  const char *start = p;
  while (*p != '\0' && *p != ',' && *p != ' ' && *p != '\t') {
    if (*p == '"' || *p == ':' || *p == '\\') return false;
    ++p;
  }
  out = {start, static_cast<size_t>(p - start)};
  return out.size != 0;
}

bool percentage(Token token, uint8_t &out) {
  if (token.size == 0 || token.size > 3) return false;
  unsigned number = 0;
  for (size_t i = 0; i < token.size; ++i) {
    const char c = token.data[i];
    if (c < '0' || c > '9') return false;
    number = number * 10U + static_cast<unsigned>(c - '0');
    if (number > 100U) return false;
  }
  out = static_cast<uint8_t>(number);
  return true;
}
}  // namespace

Frame parse_frame(const char *text) {
  if (std::strcmp(text, "AT+SETTING=enterESPTOUCH") == 0)
    return {FrameKind::SETTINGS_ENTER};
  if (std::strcmp(text, "AT+SETTING=exitESPTOUCH") == 0)
    return {FrameKind::SETTINGS_EXIT};
  if (std::strncmp(text, "AT+RESULT=", 10) == 0)
    return {FrameKind::RESULT};

  constexpr char prefix[] = "AT+UPDATE=";
  if (std::strncmp(text, prefix, sizeof(prefix) - 1) != 0) return {};
  const char *p = text + sizeof(prefix) - 1;
  Frame frame{FrameKind::UPDATE};
  while (true) {
    Token key{}, field{};
    skip_spaces(p);
    if (!quoted(p, key)) return {};
    skip_spaces(p);
    if (*p != ':') return {};
    ++p;
    skip_spaces(p);
    if (!value(p, field)) return {};
    if (equal(key, "switch")) {
      if (frame.has_switch) return {};
      if (equal(field, "on")) frame.on = true;
      else if (equal(field, "off")) frame.on = false;
      else return {};
      frame.has_switch = true;
    } else if (equal(key, "bright")) {
      if (frame.has_brightness || !percentage(field, frame.brightness)) return {};
      frame.has_brightness = true;
    }
    skip_spaces(p);
    if (*p == '\0') break;
    if (*p != ',') return {};
    ++p;
  }
  if (!frame.has_switch && !frame.has_brightness) return {};
  return frame;
}

bool FrameReader::feed(uint8_t byte, Frame &result) {
  if (byte == FRAME_END) {
    const bool complete = !discarded_ && used_ != 0;
    if (complete) {
      buffer_[used_] = '\0';
      result = parse_frame(buffer_);
    }
    reset();
    return complete;
  }
  if (discarded_) return false;
  if (used_ == 0 && byte != 'A') return false;
  if (used_ >= sizeof(buffer_) - 1 || (byte != '\t' && (byte < 0x20 || byte > 0x7E))) {
    discarded_ = true;
    return false;
  }
  buffer_[used_++] = static_cast<char>(byte);
  return false;
}

void FrameReader::reset() {
  used_ = 0;
  discarded_ = false;
}

uint8_t physical_brightness(float fraction, uint8_t minimum, uint8_t maximum) {
  if (!std::isfinite(fraction) || fraction <= 0.0f) return minimum;
  if (fraction >= 1.0f) return maximum;
  const unsigned level = static_cast<unsigned>(std::lround(fraction * maximum));
  if (level < minimum) return minimum;
  if (level > maximum) return maximum;
  return static_cast<uint8_t>(level);
}

float logical_brightness(uint8_t physical, uint8_t maximum) {
  if (maximum == 0 || physical >= maximum) return 1.0f;
  return static_cast<float>(physical) / maximum;
}

bool format_update(char *out, size_t capacity, uint64_t sequence, bool on, uint8_t brightness) {
  if (on && (brightness < 10 || brightness > 100)) return false;
  const int count = on
    ? std::snprintf(out, capacity, "AT+UPDATE=\"sequence\":\"%llu\",\"switch\":\"on\",\"bright\":%u",
                    static_cast<unsigned long long>(sequence), static_cast<unsigned>(brightness))
    : std::snprintf(out, capacity, "AT+UPDATE=\"sequence\":\"%llu\",\"switch\":\"off\"",
                    static_cast<unsigned long long>(sequence));
  return count >= 0 && static_cast<size_t>(count) < capacity;
}

}  // namespace ps16dz
}  // namespace esphome
