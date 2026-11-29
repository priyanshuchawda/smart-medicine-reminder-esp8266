#include <Arduino.h>
#include <Wire.h>
#include <RTClib.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LittleFS.h>
#include <config.h>
#include <reminder.h>

constexpr uint8_t RTC_ADDRESS = 0x68;
constexpr uint8_t OLED_ADDRESS_1 = 0x3C;
constexpr uint8_t OLED_ADDRESS_2 = 0x3D;
constexpr uint32_t BLINK_MS = 500;
constexpr uint32_t DISPLAY_REFRESH_MS = 500;
constexpr uint32_t RTC_CHECK_MS = 1000;

RTC_DS3231 rtc;
Adafruit_SSD1306 display(128, 64, &Wire, -1);
reminder::DemoFlow demo;
reminder::State state = reminder::State::Error;
uint8_t oledAddress = 0;
uint8_t alarmHour = DEFAULT_ALARM_HOUR;
uint8_t alarmMinute = DEFAULT_ALARM_MINUTE;
bool oledReady = false;
bool rtcPresent = false;
bool rtcTimeSet = false;
bool rtcValidNow = false;
bool storageReady = false;
bool acknowledgedToday = false;
bool storageFault = false;
bool demoLedOn = false;
bool realLedOn = false;
bool ackLedOn = false;
bool ledTestRunning = false;
bool ledTestOn = false;
uint8_t ledTestTransitions = 0;
uint32_t lastBlinkAt = 0;
uint32_t lastRtcCheckAt = 0;
uint32_t lastDisplayAt = 0;
uint32_t lastLedTestAt = 0;
bool dateInitialized = false;
reminder::DateTimeParts currentTime{};
char currentDateKey[11] = {};
char acknowledgedDate[11] = {};
char serialBuffer[80] = {};
uint8_t serialLength = 0;
bool serialOverflow = false;
bool settingsMode = false;
uint8_t settingsField = 0;
reminder::DateTimeParts editedClock{};
bool setRaw = HIGH;
bool setStable = HIGH;
bool changeRaw = HIGH;
bool changeStable = HIGH;
uint32_t setChangedAt = 0;
uint32_t changeChangedAt = 0;
uint32_t setPressedAt = 0;

constexpr uint8_t SETTINGS_FIELD_COUNT = 7;

void renderDisplay();
void acknowledgeReminder();

bool probeI2C(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void selectOledBus() { Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN); }
void selectRtcBus() { Wire.begin(RTC_SDA_PIN, RTC_SCL_PIN); }

void setBuiltinLed(bool on) {
  const bool high = STATUS_LED_ACTIVE_LOW ? !on : on;
  digitalWrite(STATUS_LED_PIN, high ? HIGH : LOW);
}

void setAlarmLed(bool on) {
  // Shared resistor: the two external LEDs must never conduct simultaneously.
  digitalWrite(ALARM_LED_PIN, on && !ackLedOn ? HIGH : LOW);
}

void setAckLed(bool on) {
  ackLedOn = on;
  digitalWrite(ACK_LED_PIN, on ? HIGH : LOW);
  if (on) digitalWrite(ALARM_LED_PIN, LOW);
}

const char *stateName(reminder::State value) {
  switch (value) {
    case reminder::State::Waiting: return "WAITING";
    case reminder::State::Alarm: return "ALARM";
    case reminder::State::Acknowledged: return "ACKNOWLEDGED";
    default: return "ERROR";
  }
}

const char *demoStateName(reminder::DemoState value) {
  switch (value) {
    case reminder::DemoState::Countdown: return "COUNTDOWN";
    case reminder::DemoState::Alarm: return "ALARM";
    case reminder::DemoState::Acknowledged: return "ACKNOWLEDGED";
    default: return "IDLE";
  }
}

void formatDateKey(const reminder::DateTimeParts &t, char *out, size_t size) {
  snprintf(out, size, "%04d-%02d-%02d", t.year, t.month, t.day);
}

reminder::DateTimeParts fromRtc(const DateTime &dt) {
  return {static_cast<int>(dt.year()), static_cast<int>(dt.month()),
          static_cast<int>(dt.day()), static_cast<int>(dt.hour()),
          static_cast<int>(dt.minute()), static_cast<int>(dt.second())};
}

bool readAckDate(char *out, size_t size) {
  if (!storageReady) return false;
  File file = LittleFS.open("/ack.txt", "r");
  if (!file) {
    if (!LittleFS.exists("/ack.txt")) {
      out[0] = '\0';
      return true;
    }
    return false;
  }
  String value = file.readStringUntil('\n');
  file.close();
  value.trim();
  if (value.length() > 10 || value.length() >= size) return false;
  value.toCharArray(out, size);
  return true;
}

bool persistAckDate(const char *date) {
  if (!storageReady) return false;
  File file = LittleFS.open("/ack.tmp", "w");
  if (!file) return false;
  const size_t written = file.println(date);
  file.flush();
  file.close();
  if (written == 0 || !LittleFS.exists("/ack.tmp")) return false;
  File check = LittleFS.open("/ack.tmp", "r");
  if (!check) return false;
  String verify = check.readStringUntil('\n');
  check.close();
  verify.trim();
  if (verify != date || !LittleFS.rename("/ack.tmp", "/ack.txt")) return false;
  char saved[11] = {};
  return readAckDate(saved, sizeof(saved)) && strcmp(saved, date) == 0;
}

bool loadSettings() {
  if (!storageReady) return false;
  File file = LittleFS.open("/settings.txt", "r");
  if (!file) {
    if (!LittleFS.exists("/settings.txt")) return true;
    return false;
  }
  const String line = file.readStringUntil('\n');
  file.close();
  int hour = -1;
  int minute = -1;
  char extra;
  if (sscanf(line.c_str(), "%d %d %c", &hour, &minute, &extra) != 2 ||
      hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
  alarmHour = static_cast<uint8_t>(hour);
  alarmMinute = static_cast<uint8_t>(minute);
  return true;
}

bool saveSettings() {
  if (!storageReady) return false;
  File file = LittleFS.open("/settings.tmp", "w");
  if (!file) return false;
  const size_t written = file.printf("%u %u\n", alarmHour, alarmMinute);
  file.flush();
  file.close();
  if (!written || !LittleFS.exists("/settings.tmp")) return false;
  if (LittleFS.exists("/settings.txt") && !LittleFS.remove("/settings.txt")) return false;
  return LittleFS.rename("/settings.tmp", "/settings.txt");
}

bool refreshRtc(bool report) {
  selectRtcBus();
  rtcValidNow = false;
  if (!rtcPresent || !probeI2C(RTC_ADDRESS)) {
    state = reminder::State::Error;
    if (report) Serial.println(F("ERROR: DS3231 did not acknowledge at 0x68."));
    return false;
  }
  if (rtc.lostPower()) {
    rtcTimeSet = false;
    state = reminder::State::Error;
    if (report) Serial.println(F("ERROR: RTC lost power; set local time with SET_TIME."));
    return false;
  }
  rtcTimeSet = true;
  currentTime = fromRtc(rtc.now());
  if (!reminder::validDateTime(currentTime)) {
    state = reminder::State::Error;
    if (report) Serial.println(F("ERROR: RTC returned invalid date/time; use SET_TIME."));
    return false;
  }
  rtcValidNow = true;
  char newDate[11];
  formatDateKey(currentTime, newDate, sizeof(newDate));
  if (!dateInitialized || strcmp(newDate, currentDateKey) != 0) {
    char saved[11] = {};
    if (!readAckDate(saved, sizeof(saved))) {
      storageFault = true;
      state = reminder::State::Error;
      if (report) Serial.println(F("ERROR: Could not read acknowledgement from LittleFS."));
      return false;
    }
    strcpy(currentDateKey, newDate);
    dateInitialized = true;
    strcpy(acknowledgedDate, saved);
    acknowledgedToday = strcmp(saved, currentDateKey) == 0;
    storageFault = false;
  }
  state = reminder::deriveState(true, storageReady && !storageFault,
      acknowledgedToday, reminder::dueAtOrAfter(currentTime, alarmHour, alarmMinute));
  return true;
}

void drawCheckMark(int x, int y) {
  display.drawLine(x, y + 5, x + 4, y + 9, SSD1306_WHITE);
  display.drawLine(x + 4, y + 9, x + 12, y, SSD1306_WHITE);
  display.drawLine(x, y + 6, x + 4, y + 10, SSD1306_WHITE);
  display.drawLine(x + 4, y + 10, x + 12, y + 1, SSD1306_WHITE);
}

void renderDemoDisplay() {
  const reminder::DemoState demoState = demo.state();
  display.setCursor(0, 0);
  display.setTextSize(2);
  display.println(F("Medicine"));
  display.setTextSize(1);
  display.setCursor(0, 25);
  if (demoState == reminder::DemoState::Countdown) {
    display.println(F("Time: 8:00 AM"));
    display.setCursor(0, 48);
    display.printf("Alarm in %u sec", demo.remainingSeconds(millis()));
  } else if (demoState == reminder::DemoState::Alarm) {
    display.println(F("Time: 8:00 AM"));
    display.setCursor(0, 43);
    display.println(F("TAKE MEDICINE"));
    display.setCursor(0, 55);
    display.println(F("Send ACKNOWLEDGE"));
  } else if (demoState == reminder::DemoState::Acknowledged) {
    display.setTextSize(2);
    display.setCursor(0, 34);
    display.println(F("Taken"));
    drawCheckMark(77, 35);
  }
}

void renderSettingsDisplay() {
  static const char *labels[SETTINGS_FIELD_COUNT] = {
      "Reminder hour", "Reminder minute", "Clock year", "Clock month",
      "Clock day", "Clock hour", "Clock minute"};
  char value[20];
  switch (settingsField) {
    case 0: snprintf(value, sizeof(value), "%02u", alarmHour); break;
    case 1: snprintf(value, sizeof(value), "%02u", alarmMinute); break;
    case 2: snprintf(value, sizeof(value), "%04d", editedClock.year); break;
    case 3: snprintf(value, sizeof(value), "%02d", editedClock.month); break;
    case 4: snprintf(value, sizeof(value), "%02d", editedClock.day); break;
    case 5: snprintf(value, sizeof(value), "%02d", editedClock.hour); break;
    default: snprintf(value, sizeof(value), "%02d", editedClock.minute); break;
  }
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.printf("SETTINGS %u/%u", settingsField + 1, SETTINGS_FIELD_COUNT);
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);
  display.setCursor(0, 15);
  display.println(labels[settingsField]);
  display.setTextSize(3);
  display.setCursor(0, 27);
  display.print(value);
  display.setTextSize(1);
  display.setCursor(0, 55);
  display.println(F("CHANGE:+  SET:Next"));
}

void enterSettings() {
  if (demo.state() != reminder::DemoState::Idle) demo.reset();
  editedClock = rtcValidNow ? currentTime : fromRtc(DateTime(__DATE__, __TIME__));
  settingsField = 0;
  settingsMode = true;
  ledTestRunning = false;
  setAlarmLed(false);
  setAckLed(false);
  setBuiltinLed(false);
  Serial.println(F("Settings opened. CHANGE adjusts; SET advances. Long SET saves and exits."));
  renderDisplay();
}

void finishSettings() {
  settingsMode = false;
  if (!saveSettings()) {
    storageFault = true;
    Serial.println(F("ERROR: reminder schedule could not be saved to LittleFS."));
  } else {
    storageFault = false;
    Serial.printf("Reminder saved: %02u:%02u.\n", alarmHour, alarmMinute);
  }
  if (rtcPresent && reminder::validDateTime(editedClock)) {
    selectRtcBus();
    rtc.adjust(DateTime(editedClock.year, editedClock.month, editedClock.day,
                        editedClock.hour, editedClock.minute, 0));
    dateInitialized = false;
    refreshRtc(true);
    Serial.println(F("RTC updated from button settings."));
  }
  renderDisplay();
}

void incrementSetting() {
  switch (settingsField) {
    case 0: alarmHour = static_cast<uint8_t>((alarmHour + 1) % 24); break;
    case 1: alarmMinute = static_cast<uint8_t>((alarmMinute + 1) % 60); break;
    case 2: editedClock.year = editedClock.year >= 2099 ? 2000 : editedClock.year + 1; break;
    case 3: editedClock.month = editedClock.month >= 12 ? 1 : editedClock.month + 1; break;
    case 4: editedClock.day = editedClock.day >= 31 ? 1 : editedClock.day + 1; break;
    case 5: editedClock.hour = (editedClock.hour + 1) % 24; break;
    case 6: editedClock.minute = (editedClock.minute + 1) % 60; break;
  }
  while (!reminder::validDateTime(editedClock) && editedClock.day > 1) --editedClock.day;
  renderDisplay();
}

bool updateButton(uint8_t pin, bool &raw, bool &stable,
                  uint32_t &changedAt, uint32_t now) {
  const bool sample = digitalRead(pin);
  if (sample != raw) {
    raw = sample;
    changedAt = now;
  }
  if (raw != stable && reminder::elapsed(now, changedAt, BUTTON_DEBOUNCE_MS)) {
    stable = raw;
    return true;
  }
  return false;
}

void pollButtons(uint32_t now) {
  if (updateButton(SET_BUTTON_PIN, setRaw, setStable, setChangedAt, now)) {
    Serial.println(setStable == LOW ? F("BUTTON SET pressed") : F("BUTTON SET released"));
    if (setStable == LOW) {
      setPressedAt = now;
    } else {
      const uint32_t held = now - setPressedAt;
      if (settingsMode) {
        if (held >= SET_LONG_PRESS_MS) finishSettings();
        else if (++settingsField >= SETTINGS_FIELD_COUNT) finishSettings();
        else renderDisplay();
      } else if (held >= SET_LONG_PRESS_MS) {
        enterSettings();
      } else if (demo.state() == reminder::DemoState::Alarm) {
        demo.acknowledge();
        demoLedOn = false;
        setAlarmLed(false);
        setAckLed(true);
        setBuiltinLed(true);
        Serial.println(F("Demo acknowledged by SET button; real history unchanged."));
        renderDisplay();
      } else if (demo.state() == reminder::DemoState::Countdown) {
        Serial.println(F("Demo countdown active; wait for the demo alarm."));
      } else if (state == reminder::State::Alarm) {
        acknowledgeReminder();
      }
    }
  }
  if (updateButton(CHANGE_BUTTON_PIN, changeRaw, changeStable,
                   changeChangedAt, now)) {
    Serial.println(changeStable == LOW ? F("BUTTON CHANGE pressed") : F("BUTTON CHANGE released"));
    if (changeStable == LOW && settingsMode) incrementSetting();
  }
}

void renderDisplay() {
  if (!oledReady) return;
  selectOledBus();
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  if (settingsMode) {
    renderSettingsDisplay();
  } else if (demo.state() != reminder::DemoState::Idle) {
    renderDemoDisplay();
  } else {
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println(F("SMART MEDICINE"));
    display.drawLine(0, 11, 127, 11, SSD1306_WHITE);
    display.setTextSize(2);
    display.setCursor(0, 17);
    display.print(F("Time "));
    if (currentTime.hour < 10) display.print('0');
    display.print(currentTime.hour);
    display.print(':');
    if (currentTime.minute < 10) display.print('0');
    display.print(currentTime.minute);
    display.setTextSize(1);
    display.setCursor(0, 43);
    if (state == reminder::State::Error) {
      display.println(storageFault ? F("STORAGE ERROR") : F("RTC / TIME ERROR"));
      display.setCursor(0, 55);
      display.println(storageFault ? F("Alert needs save") : F("Use SET_TIME"));
    } else if (state == reminder::State::Alarm) {
      display.println(F("TAKE MEDICINE NOW"));
      display.setCursor(0, 55);
      display.println(F("Send ACKNOWLEDGE"));
    } else if (state == reminder::State::Acknowledged) {
      display.println(F("Medicine Taken"));
      drawCheckMark(91, 40);
    } else {
      display.printf("Next dose %02u:%02u", alarmHour, alarmMinute);
      display.setCursor(0, 55);
      display.println(F("Waiting"));
    }
  }
  display.display();
}

void acknowledgeReminder() {
  const bool due = rtcValidNow && reminder::dueAtOrAfter(currentTime, alarmHour, alarmMinute);
  if (!reminder::mayAcknowledge(state, due)) return;
  if (!persistAckDate(currentDateKey)) {
    storageFault = true;
    state = reminder::State::Error;
    Serial.println(F("ERROR: acknowledgement could not be saved; reminder remains active."));
    renderDisplay();
    return;
  }
  strcpy(acknowledgedDate, currentDateKey);
  storageFault = false;
  acknowledgedToday = true;
  state = reminder::State::Acknowledged;
  setAlarmLed(false);
  setAckLed(true);
  setBuiltinLed(true);
  Serial.println(F("Acknowledged and saved."));
  renderDisplay();
}

void scanBus(uint8_t sda, uint8_t scl, const char *label) {
  Wire.begin(sda, scl);
  Serial.printf("I2C scan (%s):\n", label);
  uint8_t count = 0;
  for (uint8_t address = 1; address < 127; ++address) {
    if (probeI2C(address)) {
      Serial.printf("  0x%02X\n", address);
      ++count;
    }
    yield();
  }
  if (!count) Serial.println(F("  no devices found"));
}

void scanI2C() {
  scanBus(OLED_SDA_PIN, OLED_SCL_PIN, "shared OLED/RTC bus D2/D1");
  selectOledBus();
  oledAddress = probeI2C(OLED_ADDRESS_1) ? OLED_ADDRESS_1 :
      (probeI2C(OLED_ADDRESS_2) ? OLED_ADDRESS_2 : 0);
  oledReady = oledAddress && display.begin(SSD1306_SWITCHCAPVCC, oledAddress);
  if (oledReady) {
    Serial.printf("OLED initialized at 0x%02X.\n", oledAddress);
    renderDisplay();
  } else {
    Serial.println(F("OLED address was not found or display initialization failed."));
  }
}

void printStatus() {
  Serial.printf("State: %s\n", stateName(state));
  Serial.print(F("RTC: "));
  if (rtcValidNow) {
    Serial.printf("%04d-%02d-%02d %02d:%02d:%02d\n", currentTime.year,
        currentTime.month, currentTime.day, currentTime.hour,
        currentTime.minute, currentTime.second);
  } else Serial.println(F("unavailable or invalid"));
  Serial.printf("RTC time valid and set: %s\n", rtcTimeSet ? "yes" : "no");
  Serial.printf("RTC 0x68: %s\n", rtcPresent ? "present" : "missing");
  Serial.printf("OLED: %s", oledReady ? "present at " : "missing");
  if (oledReady) Serial.printf("0x%02X\n", oledAddress);
  else Serial.println();
  Serial.printf("Acknowledged today: %s\n", acknowledgedToday ? "yes" : "no");
  Serial.printf("Saved acknowledgement date: %s\n", acknowledgedDate[0] ? acknowledgedDate : "none");
  Serial.printf("LittleFS: %s\n", storageReady ? "ready" : "error");
  Serial.printf("Demo: %s\n", demoStateName(demo.state()));
  Serial.printf("Reminder time: %02u:%02u\n", alarmHour, alarmMinute);
  Serial.println(F("Buttons: SET=D5, CHANGE=D7 (active-low)"));
  Serial.println(F("Buzzer: disabled; no GPIO assigned"));
}

void printHelp() {
  Serial.println(F("Commands: HELP, STATUS, SCAN, SET_TIME YYYY-MM-DD HH:MM:SS,"));
  Serial.println(F("          SET_REMINDER HH:MM, ACKNOWLEDGE, DEMO, RESET_DEMO,"));
  Serial.println(F("          EXIT_DEMO, TEST_LED, CLEAR_ACK."));
  Serial.println(F("Hold SET for on-device settings."));
}

bool parseAndSetTime(char *command) {
  int year, month, day, hour, minute, second;
  char extra;
  const int fields = sscanf(command, "SET_TIME %d-%d-%d %d:%d:%d %c",
      &year, &month, &day, &hour, &minute, &second, &extra);
  reminder::DateTimeParts requested{year, month, day, hour, minute, second};
  if (fields != 6 || !reminder::validDateTime(requested)) {
    Serial.println(F("Usage: SET_TIME YYYY-MM-DD HH:MM:SS (valid 2000-2099 local time)"));
    return false;
  }
  selectRtcBus();
  if (!rtcPresent || !probeI2C(RTC_ADDRESS)) {
    Serial.println(F("ERROR: DS3231 not detected at 0x68."));
    return false;
  }
  rtc.adjust(DateTime(year, month, day, hour, minute, second));
  rtcTimeSet = true;
  dateInitialized = false;
  if (!refreshRtc(true)) return false;
  Serial.println(F("RTC time set. Reminder state recalculated."));
  renderDisplay();
  return true;
}

void processCommand(char *line) {
  for (char *p = line; *p; ++p) *p = static_cast<char>(toupper(*p));
  if (!strcmp(line, "HELP")) printHelp();
  else if (!strcmp(line, "STATUS")) { refreshRtc(false); printStatus(); }
  else if (!strcmp(line, "SCAN")) scanI2C();
  else if (!strcmp(line, "CLEAR_ACK")) {
    const bool removed = !storageReady || !LittleFS.exists("/ack.txt") ||
        LittleFS.remove("/ack.txt");
    if (!storageReady || !removed) {
      Serial.println(F("ERROR: could not clear saved acknowledgement."));
    } else {
      acknowledgedDate[0] = '\0';
      acknowledgedToday = false;
      dateInitialized = false;
      refreshRtc(false);
      Serial.println(F("Saved acknowledgement cleared; reminder recalculated."));
      renderDisplay();
    }
  }
  else if (!strncmp(line, "SET_TIME ", 9)) parseAndSetTime(line);
  else if (!strncmp(line, "SET_REMINDER ", 13)) {
    int hour = -1, minute = -1;
    char extra;
    if (sscanf(line + 13, "%d:%d %c", &hour, &minute, &extra) != 2 ||
        hour < 0 || hour > 23 || minute < 0 || minute > 59) {
      Serial.println(F("Usage: SET_REMINDER HH:MM (24-hour local time)"));
    } else {
      alarmHour = static_cast<uint8_t>(hour);
      alarmMinute = static_cast<uint8_t>(minute);
      if (!saveSettings()) Serial.println(F("ERROR: could not save reminder time."));
      else Serial.printf("Reminder time saved: %02u:%02u\n", alarmHour, alarmMinute);
      dateInitialized = false;
      refreshRtc(false);
      renderDisplay();
    }
  }
  else if (!strcmp(line, "DEMO") || !strcmp(line, "RESET_DEMO")) {
    demo.start(millis());
    demoLedOn = false;
    setAlarmLed(false);
    setAckLed(false);
    setBuiltinLed(false);
    Serial.println(F("Demo started: Medicine / Time: 8:00 AM; alarm begins in 5 seconds."));
    renderDisplay();
  } else if (!strcmp(line, "EXIT_DEMO")) {
    demo.reset();
    demoLedOn = false;
    setAlarmLed(false);
    setAckLed(false);
    setBuiltinLed(state == reminder::State::Acknowledged);
    Serial.println(F("Demo ended; live reminder state restored."));
    renderDisplay();
  } else if (!strcmp(line, "ACKNOWLEDGE")) {
    if (demo.state() == reminder::DemoState::Alarm) {
      demo.acknowledge();
      demoLedOn = false;
      setAlarmLed(false);
      setAckLed(true);
      setBuiltinLed(true);
      Serial.println(F("Demo acknowledged; real RTC and medication history unchanged."));
      renderDisplay();
    } else if (demo.state() == reminder::DemoState::Countdown) {
      Serial.println(F("Demo countdown is running; wait for its alarm."));
    } else if (demo.state() == reminder::DemoState::Acknowledged) {
      Serial.println(F("Demo already acknowledged; use RESET_DEMO to repeat."));
    } else {
      refreshRtc(false);
      if (state == reminder::State::Alarm) acknowledgeReminder();
      else Serial.println(F("No active demo or due reminder to acknowledge."));
    }
  } else if (!strcmp(line, "TEST_LED")) {
    ledTestRunning = true;
    ledTestTransitions = 0;
    lastLedTestAt = millis();
    setAlarmLed(false);
    setAckLed(false);
    Serial.println(F("External LED test started: alternates D6 red and D0 green."));
  } else Serial.println(F("Unknown command. Send HELP."));
}

void pollSerial() {
  while (Serial.available()) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r') continue;
    if (c == '\n') {
      if (serialOverflow) Serial.println(F("ERROR: command too long."));
      else if (serialLength) {
        serialBuffer[serialLength] = '\0';
        processCommand(serialBuffer);
      }
      serialLength = 0;
      serialOverflow = false;
    } else if (static_cast<size_t>(serialLength) + 1U < sizeof(serialBuffer)) {
      serialBuffer[serialLength++] = c;
    } else serialOverflow = true;
  }
}

void initializeI2CDevices() {
  selectOledBus();
  if (probeI2C(OLED_ADDRESS_1)) oledAddress = OLED_ADDRESS_1;
  else if (probeI2C(OLED_ADDRESS_2)) oledAddress = OLED_ADDRESS_2;
  if (oledAddress) oledReady = display.begin(SSD1306_SWITCHCAPVCC, oledAddress);
  selectRtcBus();
  rtcPresent = probeI2C(RTC_ADDRESS);
  if (rtcPresent) rtcPresent = rtc.begin();
  Serial.printf("DS3231 0x68: %s\n", rtcPresent ? "found" : "not found");
  if (oledReady) Serial.printf("SSD1306 OLED 0x%02X: initialized\n", oledAddress);
  else Serial.println(F("SSD1306 OLED not acknowledged at 0x3C or 0x3D."));
}

void initializeStorage() {
  storageReady = LittleFS.begin();
  if (!storageReady) {
    storageFault = true;
    Serial.println(F("ERROR: LittleFS mount failed; acknowledgements cannot persist."));
  } else if (!loadSettings()) {
    alarmHour = DEFAULT_ALARM_HOUR;
    alarmMinute = DEFAULT_ALARM_MINUTE;
    Serial.println(F("ERROR: settings file invalid; using default reminder 08:00."));
  }
}

void updateDemo(uint32_t now) {
  if (demo.update(now)) {
    Serial.println(F("Demo alarm active. Send ACKNOWLEDGE to finish."));
    renderDisplay();
  }
}

void updateLedTest(uint32_t now) {
  if (!ledTestRunning || !reminder::elapsed(now, lastLedTestAt, 1000)) return;
  lastLedTestAt = now;
  const uint8_t phase = ledTestTransitions % 4;
  setAlarmLed(phase < 2);
  setAckLed(phase >= 2);
  if (++ledTestTransitions >= 10) {
    ledTestRunning = false;
    setAlarmLed(false);
    setAckLed(false);
    setBuiltinLed(state == reminder::State::Acknowledged);
    Serial.println(F("External LED test finished."));
  } else {
    Serial.println((phase < 2) ? F("LED test: D6 RED") : F("LED test: D0 GREEN"));
  }
}

void updateAlarmLeds(uint32_t now) {
  if (settingsMode) {
    setAlarmLed(false);
    setAckLed(false);
    setBuiltinLed(false);
    return;
  }
  const reminder::DemoState demoState = demo.state();
  if (demoState != reminder::DemoState::Idle) {
    if (demoState == reminder::DemoState::Alarm &&
        reminder::elapsed(now, lastBlinkAt, BLINK_MS)) {
      lastBlinkAt = now;
      demoLedOn = !demoLedOn;
      setAlarmLed(demoLedOn);
    } else if (demoState != reminder::DemoState::Alarm) {
      demoLedOn = false;
      setAlarmLed(false);
      setAckLed(demoState == reminder::DemoState::Acknowledged);
    }
    if (!ledTestRunning) setBuiltinLed(demoState == reminder::DemoState::Acknowledged);
    return;  // Demo owns indicators but never changes real acknowledgement state.
  }

  const bool alarmDue = state == reminder::State::Alarm ||
      (storageFault && rtcValidNow &&
       reminder::dueAtOrAfter(currentTime, alarmHour, alarmMinute) && !acknowledgedToday);
  if (alarmDue && reminder::elapsed(now, lastBlinkAt, BLINK_MS)) {
    lastBlinkAt = now;
    realLedOn = !realLedOn;
    setAlarmLed(realLedOn);
  } else if (!alarmDue) {
    realLedOn = false;
    setAlarmLed(false);
  }
  if (!ledTestRunning) setBuiltinLed(state == reminder::State::Acknowledged);
  setAckLed(state == reminder::State::Acknowledged);
}

void setup() {
  Serial.begin(115200);
  pinMode(STATUS_LED_PIN, OUTPUT);
  pinMode(ALARM_LED_PIN, OUTPUT);
  pinMode(ACK_LED_PIN, OUTPUT);
  pinMode(SET_BUTTON_PIN, INPUT_PULLUP);
  pinMode(CHANGE_BUTTON_PIN, INPUT_PULLUP);
  setBuiltinLed(false);
  setAlarmLed(false);
  setAckLed(false);
  initializeI2CDevices();
  initializeStorage();
  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  if (rtcPresent) refreshRtc(true);
  else state = reminder::State::Error;
  setBuiltinLed(state == reminder::State::Acknowledged);
  renderDisplay();
  Serial.printf("Medicine reminder ready. Daily schedule: %02u:%02u local RTC time.\n",
                alarmHour, alarmMinute);
  printHelp();
}

void loop() {
  pollSerial();
  const uint32_t now = millis();
  updateDemo(now);
  updateLedTest(now);
  pollButtons(now);
  if (reminder::elapsed(now, lastRtcCheckAt, RTC_CHECK_MS)) {
    lastRtcCheckAt = now;
    refreshRtc(false);
  }
  updateAlarmLeds(now);
  if (reminder::elapsed(now, lastDisplayAt, DISPLAY_REFRESH_MS)) {
    lastDisplayAt = now;
    renderDisplay();
  }
}
