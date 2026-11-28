#pragma once

#include <Arduino.h>

constexpr uint8_t OLED_SDA_PIN = D2;
constexpr uint8_t OLED_SCL_PIN = D1;
constexpr uint8_t RTC_SDA_PIN = D7;
constexpr uint8_t RTC_SCL_PIN = D5;
constexpr uint8_t ACK_SWITCH_PIN = D7;
constexpr bool ACK_SWITCH_ENABLED = false;  // initial prototype uses serial acknowledgement
constexpr uint8_t BUZZER_PIN = D6;
constexpr uint8_t STATUS_LED_PIN = LED_BUILTIN;
constexpr bool STATUS_LED_ACTIVE_LOW = true;
constexpr uint8_t ALARM_HOUR = 8;
constexpr uint8_t ALARM_MINUTE = 0;

// Leave disabled until the buzzer voltage/current and type are verified.
enum class BuzzerMode : uint8_t { Disabled, Active, Passive };
constexpr BuzzerMode BUZZER_MODE = BuzzerMode::Disabled;
