# SPDX-License-Identifier: MIT
# Original component: Copyright (c) 2021 Alexander Ryazanov
from esphome import automation, codegen as cg, config_validation as cv
from esphome.components import light, uart
from esphome.const import (
    CONF_DEFAULT_TRANSITION_LENGTH,
    CONF_GAMMA_CORRECT,
    CONF_MAX_VALUE,
    CONF_MIN_VALUE,
    CONF_OUTPUT_ID,
    CONF_TRIGGER_ID,
)

DEPENDENCIES = ["uart"]
CODEOWNERS = ["@alryaz"]

ps16dz_ns = cg.esphome_ns.namespace("ps16dz")
PS16DZLight = ps16dz_ns.class_(
    "PS16DZLight", light.LightOutput, uart.UARTDevice, cg.Component
)
PS16DZSettingsEnterTrigger = ps16dz_ns.class_(
    "PS16DZSettingsEnterTrigger", automation.Trigger.template()
)
PS16DZSettingsExitTrigger = ps16dz_ns.class_(
    "PS16DZSettingsExitTrigger", automation.Trigger.template()
)

CONF_ON_SETTINGS_ENTER = "on_settings_enter"
CONF_ON_SETTINGS_EXIT = "on_settings_exit"


def validate_range(config):
    if config[CONF_MIN_VALUE] >= config[CONF_MAX_VALUE]:
        raise cv.Invalid("min_value must be strictly less than max_value")
    return config


CONFIG_SCHEMA = cv.All(
    light.BRIGHTNESS_ONLY_LIGHT_SCHEMA.extend(
        {
            cv.GenerateID(CONF_OUTPUT_ID): cv.declare_id(PS16DZLight),
            cv.Optional(CONF_GAMMA_CORRECT, default=0): cv.positive_float,
            cv.Optional(CONF_DEFAULT_TRANSITION_LENGTH, default="0s"):
                cv.positive_time_period_milliseconds,
            cv.Optional(CONF_MIN_VALUE, default=10): cv.int_range(min=10, max=99),
            cv.Optional(CONF_MAX_VALUE, default=100): cv.int_range(min=11, max=100),
            cv.Optional(CONF_ON_SETTINGS_ENTER): automation.validate_automation(
                {cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(PS16DZSettingsEnterTrigger)}
            ),
            cv.Optional(CONF_ON_SETTINGS_EXIT): automation.validate_automation(
                {cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(PS16DZSettingsExitTrigger)}
            ),
        }
    ).extend(uart.UART_DEVICE_SCHEMA).extend(cv.COMPONENT_SCHEMA),
    validate_range,
)

FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema(
    "ps16dz", baud_rate=19200, require_tx=True, require_rx=True,
    data_bits=8, parity="NONE", stop_bits=1,
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_OUTPUT_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    cg.add(var.set_min_value(config[CONF_MIN_VALUE]))
    cg.add(var.set_max_value(config[CONF_MAX_VALUE]))
    await light.register_light(var, config)
    for key in (CONF_ON_SETTINGS_ENTER, CONF_ON_SETTINGS_EXIT):
        for conf in config.get(key, []):
            trigger = cg.new_Pvariable(conf[CONF_TRIGGER_ID], var)
            await automation.build_automation(trigger, [], conf)
