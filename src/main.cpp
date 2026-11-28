#include <Arduino.h>
#include <Wire.h>
#include <RTClib.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LittleFS.h>

// NodeMCU V3 + DS3231 + 128x64 SSD1306 I2C OLED.
// RTC and OLED share D1 (SCL) / D2 (SDA), at 0x68 and usually 0x3C.
constexpr uint8_t OLED_ADDRESS = 0x3C;
constexpr uint8_t RED_LED_PIN = D5;
constexpr uint8_t GREEN_LED_PIN = D0;
constexpr uint8_t BUZZER_PIN = D6;
constexpr uint8_t ACK_SWITCH_PIN = D7; // switch between pin and GND
constexpr uint8_t ALARM_HOUR = 8;
constexpr uint8_t ALARM_MINUTE = 0;
constexpr uint32_t BLINK_INTERVAL_MS = 500;
constexpr uint32_t BEEP_INTERVAL_MS = 700;
constexpr uint32_t BEEP_LENGTH_MS = 180;
constexpr uint32_t DEBOUNCE_MS = 35;

RTC_DS3231 rtc;
Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool rtcReady = false;
bool displayReady = false;
bool alarmActive = false;
bool acknowledgedToday = false;
bool lastRawSwitch = HIGH;
bool stableSwitch = HIGH;
uint32_t switchChangedAt = 0;
uint32_t lastBlinkAt = 0;
uint32_t lastBeepAt = 0;
bool redOn = false;

String dateKey(const DateTime &now) {
  char key[16];
  snprintf(key, sizeof(key), "%04u-%02u-%02u", now.year(), now.month(), now.day());
  return String(key);
}

String readAcknowledgedDate() {
  File file = LittleFS.open("/ack.txt", "r");
  if (!file) return String();
  String value = file.readStringUntil('\n');
  file.close();
  value.trim();
  return value;
}

void saveAcknowledgedDate(const String &key) {
  File file = LittleFS.open("/ack.txt", "w");
  if (!file) return;
  file.println(key);
  file.close();
}

void stopAlarmOutputs() {
  digitalWrite(RED_LED_PIN, LOW);
  noTone(BUZZER_PIN);
  redOn = false;
}

void updateDisplay(const DateTime &now) {
  if (!displayReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("SMART MEDICINE"));
  display.drawLine(0, 12, 127, 12, SSD1306_WHITE);
  display.setCursor(0, 19);
  display.print(F("Time: "));
  if (now.hour() < 10) display.print('0');
  display.print(now.hour());
  display.print(':');
  if (now.minute() < 10) display.print('0');
  display.println(now.minute());
  if (acknowledgedToday) {
    display.setTextSize(2);
    display.setCursor(0, 36);
    display.println(F("Taken!"));
    display.setTextSize(1);
    display.setCursor(0, 56);
    display.println(F("Next dose: 08:00"));
  } else if (alarmActive) {
    display.setTextSize(2);
    display.setCursor(0, 36);
    display.println(F("MEDICINE!"));
    display.setTextSize(1);
    display.setCursor(0, 56);
    display.println(F("Press switch"));
  } else {
    display.setCursor(0, 42);
    display.println(F("Next dose: 08:00"));
    display.setCursor(0, 56);
    display.println(F("Waiting"));
  }
  display.display();
}

void acknowledge(const DateTime &now) {
  acknowledgedToday = true;
  alarmActive = false;
  saveAcknowledgedDate(dateKey(now));
  stopAlarmOutputs();
  digitalWrite(GREEN_LED_PIN, HIGH);
  updateDisplay(now);
}

void setup() {
  Serial.begin(115200);
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(ACK_SWITCH_PIN, INPUT_PULLUP);
  digitalWrite(RED_LED_PIN, LOW);
  digitalWrite(GREEN_LED_PIN, LOW);
  noTone(BUZZER_PIN);

  Wire.begin(D2, D1); // SDA, SCL
  displayReady = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  if (displayReady) {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println(F("SMART MEDICINE"));
    display.println(F("Starting..."));
    display.display();
  } else {
    Serial.println(F("SSD1306 OLED not found at 0x3C; try 0x3D if needed."));
  }

  if (!LittleFS.begin()) Serial.println(F("LittleFS mount failed; acknowledgement will not persist."));
  rtcReady = rtc.begin();
  if (!rtcReady) {
    Serial.println(F("DS3231 not found at I2C address 0x68."));
    return;
  }
  if (rtc.lostPower()) {
    // Uses the computer's local time captured when this firmware was compiled.
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    Serial.println(F("RTC was reset; set to firmware compile time. Verify the PC clock."));
  }

  DateTime now = rtc.now();
  acknowledgedToday = (readAcknowledgedDate() == dateKey(now));
  const bool due = (now.hour() > ALARM_HOUR) ||
                   (now.hour() == ALARM_HOUR && now.minute() >= ALARM_MINUTE);
  alarmActive = due && !acknowledgedToday;
  digitalWrite(GREEN_LED_PIN, acknowledgedToday ? HIGH : LOW);
  updateDisplay(now);
  Serial.println(F("Reminder ready. Daily alarm is 08:00 RTC time."));
}

void loop() {
  if (!rtcReady) {
    delay(250);
    return;
  }

  DateTime now = rtc.now();
  const String today = dateKey(now);
  static String trackedDate;
  if (trackedDate != today) {
    trackedDate = today;
    acknowledgedToday = (readAcknowledgedDate() == today);
    alarmActive = false;
    stopAlarmOutputs();
    digitalWrite(GREEN_LED_PIN, acknowledgedToday ? HIGH : LOW);
    updateDisplay(now);
  }

  const bool due = (now.hour() > ALARM_HOUR) ||
                   (now.hour() == ALARM_HOUR && now.minute() >= ALARM_MINUTE);
  if (due && !acknowledgedToday) alarmActive = true;

  const bool rawSwitch = digitalRead(ACK_SWITCH_PIN);
  if (rawSwitch != lastRawSwitch) {
    lastRawSwitch = rawSwitch;
    switchChangedAt = millis();
  }
  if ((millis() - switchChangedAt) >= DEBOUNCE_MS && rawSwitch != stableSwitch) {
    stableSwitch = rawSwitch;
    if (stableSwitch == LOW && alarmActive) acknowledge(now);
  }

  if (alarmActive && !acknowledgedToday) {
    if (millis() - lastBlinkAt >= BLINK_INTERVAL_MS) {
      lastBlinkAt = millis();
      redOn = !redOn;
      digitalWrite(RED_LED_PIN, redOn ? HIGH : LOW);
    }
    if (millis() - lastBeepAt >= BEEP_INTERVAL_MS) {
      lastBeepAt = millis();
      tone(BUZZER_PIN, 2200, BEEP_LENGTH_MS);
    }
  } else {
    stopAlarmOutputs();
  }

  static uint32_t lastDisplayAt = 0;
  if (millis() - lastDisplayAt >= 1000) {
    lastDisplayAt = millis();
    updateDisplay(now);
  }
  delay(5);
}
