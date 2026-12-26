// SPDX-License-Identifier: MIT
// Original component: Copyright (c) 2021 Alexander Ryazanov
#pragma once

#include "esphome/components/light/light_output.h"
#include "esphome/components/light/light_state.h"
#include "esphome/components/uart/uart.h"
#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "ps16dz_protocol.h"

namespace esphome {
namespace ps16dz {

class PS16DZLight : public light::LightOutput, public uart::UARTDevice, public Component {
 public:
  light::LightTraits get_traits() override;
  void setup_state(light::LightState *state) override { state_ = state; }
  void write_state(light::LightState *state) override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_min_value(uint8_t value) { min_value_ = value; }
  void set_max_value(uint8_t value) { max_value_ = value; }

  void add_on_settings_enter_callback(std::function<void()> callback) {
    settings_enter_callback_.add(std::move(callback));
  }
  void add_on_settings_exit_callback(std::function<void()> callback) {
    settings_exit_callback_.add(std::move(callback));
  }

 protected:
  void send_frame_(const char *message);
  void handle_frame_(const Frame &frame);

  light::LightState *state_{nullptr};
  FrameReader reader_;
  uint32_t last_rx_ms_{0};
  uint64_t sequence_{1000000000000ULL};
  uint8_t min_value_{10};
  uint8_t max_value_{100};

  // Cache reports and transmitted intent independently of their confirmation.
  bool have_switch_{false};
  bool last_switch_{false};
  bool have_brightness_{false};
  uint8_t last_brightness_{0};
  bool in_settings_mode_{false};
  bool suppress_report_write_{false};
  bool report_switch_{false};
  uint8_t report_brightness_{0};

  CallbackManager<void()> settings_enter_callback_;
  CallbackManager<void()> settings_exit_callback_;
};

class PS16DZSettingsEnterTrigger : public Trigger<> {
 public:
  explicit PS16DZSettingsEnterTrigger(PS16DZLight *parent) {
    parent->add_on_settings_enter_callback([this]() { this->trigger(); });
  }
};

class PS16DZSettingsExitTrigger : public Trigger<> {
 public:
  explicit PS16DZSettingsExitTrigger(PS16DZLight *parent) {
    parent->add_on_settings_exit_callback([this]() { this->trigger(); });
  }
};

}  // namespace ps16dz
}  // namespace esphome
