// SPDX-License-Identifier: MIT
// Original component: Copyright (c) 2021 Alexander Ryazanov
#include "ps16dz_light.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome {
namespace ps16dz {
static const char *const TAG = "ps16dz";

light::LightTraits PS16DZLight::get_traits() {
  light::LightTraits traits;
  traits.set_supported_color_modes({light::ColorMode::BRIGHTNESS});
  return traits;
}

void PS16DZLight::send_frame_(const char *message) {
  this->write_str(message);
  this->write_byte(FRAME_END);
  // Do not wait for UART transmission to complete in the main loop.
}

void PS16DZLight::write_state(light::LightState *state) {
  // Send the final target, not every intermediate value of a software fade.
  // Brightness is retained by ESPHome while off.
  const bool on = state->remote_values.is_on();
  const uint8_t brightness = physical_brightness(
      state->gamma_correct_lut(state->remote_values.get_brightness()),
      min_value_, max_value_);

  if (suppress_report_write_) {
    suppress_report_write_ = false;
    if (report_switch_ == on && (!on || report_brightness_ == brightness))
      return;
  }
  if (have_switch_ && last_switch_ == on &&
      (!on || (have_brightness_ && last_brightness_ == brightness)))
    return;

  char command[FRAME_CAPACITY];
  if (!format_update(command, sizeof(command), ++sequence_, on, brightness)) {
    ESP_LOGW(TAG, "Cannot encode requested dimmer state");
    return;
  }
  send_frame_(command);
  have_switch_ = true;
  last_switch_ = on;
  if (on) {
    have_brightness_ = true;
    last_brightness_ = brightness;
  }
}

void PS16DZLight::handle_frame_(const Frame &frame) {
  switch (frame.kind) {
    case FrameKind::RESULT:
      // Preserve the established driver behaviour: a RESULT is not a state report.
      return;
    case FrameKind::SETTINGS_ENTER:
      if (!in_settings_mode_) {
        in_settings_mode_ = true;
        settings_enter_callback_.call();
      }
      return;
    case FrameKind::SETTINGS_EXIT:
      if (in_settings_mode_) {
        in_settings_mode_ = false;
        settings_exit_callback_.call();
      }
      return;
    case FrameKind::INVALID:
      ESP_LOGV(TAG, "Ignored invalid UART frame");
      return;
    case FrameKind::UPDATE:
      break;
  }

  // The documented protocol acknowledges valid reports. Do not send an UPDATE
  // back just because a panel button changed the physical state.
  send_frame_("AT+SEND=ok");

  if (frame.has_switch) {
    have_switch_ = true;
    last_switch_ = frame.on;
  }
  if (frame.has_brightness && frame.brightness != 0) {
    have_brightness_ = true;
    last_brightness_ = frame.brightness;
  }
  if (state_ == nullptr) return;

  const bool on = frame.has_switch ? frame.on : state_->remote_values.is_on();
  const float level = frame.has_brightness && frame.brightness != 0
      ? state_->gamma_uncorrect_lut(logical_brightness(frame.brightness, max_value_))
      : state_->remote_values.get_brightness();

  // A LightCall also runs the normal ESPHome state publication and persistence.
  // Suppress only the matching scheduled write, not a later different command
  // issued by Home Assistant or by an automation reacting to the report.
  if (on == state_->remote_values.is_on() &&
      level == state_->remote_values.get_brightness()) return;

  suppress_report_write_ = true;
  report_switch_ = on;
  report_brightness_ = physical_brightness(state_->gamma_correct_lut(level),
                                            min_value_, max_value_);
  auto call = state_->make_call();
  call.set_color_mode(light::ColorMode::BRIGHTNESS);
  call.set_state(on);
  call.set_brightness(level);
  call.set_transition_length(0);
  call.perform();
}

void PS16DZLight::loop() {
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - last_rx_ms_) > 250U) reader_.reset();

  // Limit work per scheduler pass, independently of incoming UART traffic.
  for (unsigned i = 0; i < 128 && this->available(); ++i) {
    uint8_t byte;
    if (!this->read_byte(&byte)) break;
    last_rx_ms_ = now;
    Frame frame;
    if (reader_.feed(byte, frame)) handle_frame_(frame);
  }
}

void PS16DZLight::dump_config() {
  ESP_LOGCONFIG(TAG, "PS-16-DZ dimmer (Nuvoton UART)");
  ESP_LOGCONFIG(TAG, "  Physical brightness range: %u-%u%%",
                static_cast<unsigned>(min_value_), static_cast<unsigned>(max_value_));
  this->check_uart_settings(19200);
}

}  // namespace ps16dz
}  // namespace esphome
