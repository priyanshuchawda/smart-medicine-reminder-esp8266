#pragma once

#include <Arduino.h>

constexpr uint8_t OLED_SDA_PIN = D2;
constexpr uint8_t OLED_SCL_PIN = D1;
constexpr uint8_t RTC_SDA_PIN = OLED_SDA_PIN;
constexpr uint8_t RTC_SCL_PIN = OLED_SCL_PIN;
constexpr uint8_t ALARM_LED_PIN = D6;
constexpr uint8_t ACK_LED_PIN = D0;
constexpr uint8_t SET_BUTTON_PIN = D5;
constexpr uint8_t CHANGE_BUTTON_PIN = D7;
constexpr uint8_t STATUS_LED_PIN = LED_BUILTIN;
constexpr bool STATUS_LED_ACTIVE_LOW = true;
constexpr uint8_t DEFAULT_ALARM_HOUR = 8;
constexpr uint8_t DEFAULT_ALARM_MINUTE = 0;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 35;
constexpr uint32_t SET_LONG_PRESS_MS = 800;

// Buzzer support intentionally has no pin assignment until its electrical
// requirements are verified and a separate GPIO is selected.
