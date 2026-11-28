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
constexpr uint32_t DEBOUNCE_MS = 35;
constexpr uint32_t BLINK_MS = 500;
constexpr uint32_t BEEP_PERIOD_MS = 700;
constexpr uint32_t BEEP_LENGTH_MS = 180;
constexpr uint32_t DISPLAY_REFRESH_MS = 500;
constexpr uint32_t RTC_CHECK_MS = 1000;
constexpr uint32_t LED_TEST_STEP_MS = 200;
constexpr uint32_t BUZZER_TEST_LENGTH_MS = 1000;
constexpr uint16_t PASSIVE_TONE_HZ = 2200;

RTC_DS3231 rtc;
Adafruit_SSD1306 display(128, 64, &Wire, -1);
reminder::SwitchDebouncer switchDebouncer;
reminder::State state = reminder::State::Error;
uint8_t oledAddress = 0;
bool oledReady = false;
bool rtcPresent = false;
bool rtcTimeSet = false;
bool storageReady = false;
bool acknowledgedToday = false;
bool demoAlarm = false;
bool alarmLedOn = false;
bool buzzerOn = false;
bool ledTestRunning = false;
bool ledTestOn = false;
bool buzzerTestRunning = false;
bool buzzerPulseRunning = false;
bool storageFault = false;
uint8_t ledTestTransitions = 0;
uint32_t lastBlinkAt = 0;
uint32_t lastBeepAt = 0;
uint32_t lastRtcCheckAt = 0;
uint32_t lastDisplayAt = 0;
uint32_t lastLedTestAt = 0;
uint32_t buzzerTestUntil = 0;
uint32_t buzzerPulseUntil = 0;
bool dateInitialized = false;
reminder::DateTimeParts currentTime{};
char currentDateKey[11] = {};
char acknowledgedDate[11] = {};
char serialBuffer[80] = {};
uint8_t serialLength = 0;
bool serialOverflow = false;

bool probeI2C(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void setStatusLed(bool on) {
  const bool pinHigh = STATUS_LED_ACTIVE_LOW ? !on : on;
  digitalWrite(STATUS_LED_PIN, pinHigh ? HIGH : LOW);
}

const char *stateName(reminder::State value) {
  switch (value) {
    case reminder::State::Waiting: return "WAITING";
    case reminder::State::Alarm: return "ALARM";
    case reminder::State::Acknowledged: return "ACKNOWLEDGED";
    default: return "ERROR";
  }
}

void formatDateKey(const reminder::DateTimeParts &t, char *out, size_t size) {
  snprintf(out, size, "%04d-%02d-%02d", t.year, t.month, t.day);
}

void selectOledBus() {
  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
}

void selectRtcBus() {
  Wire.begin(RTC_SDA_PIN, RTC_SCL_PIN);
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
    // A missing record means no acknowledgement has been stored yet.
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

bool refreshRtc(bool report) {
  selectRtcBus();
  if (!rtcPresent || !probeI2C(RTC_ADDRESS)) {
    state = reminder::State::Error;
    if (report) Serial.println(F("ERROR: DS3231 did not acknowledge at 0x68."));
    return false;
  }
  if (rtc.lostPower()) {
    rtcTimeSet = false;
    state = reminder::State::Error;
    if (report) Serial.println(F("ERROR: RTC lost power; set its local time with SET_TIME."));
    return false;
  }
  rtcTimeSet = true;
  const DateTime now = rtc.now();
  currentTime = fromRtc(now);
  if (!reminder::validDateTime(currentTime)) {
    state = reminder::State::Error;
    if (report) Serial.println(F("ERROR: RTC returned an invalid date/time; use SET_TIME."));
    return false;
  }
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
      acknowledgedToday, reminder::dueAtOrAfter(currentTime, ALARM_HOUR, ALARM_MINUTE));
  return true;
}

void drawCheckMark(int x, int y) {
  display.drawLine(x, y + 5, x + 4, y + 9, SSD1306_WHITE);
  display.drawLine(x + 4, y + 9, x + 12, y, SSD1306_WHITE);
  display.drawLine(x, y + 6, x + 4, y + 10, SSD1306_WHITE);
  display.drawLine(x + 4, y + 10, x + 12, y + 1, SSD1306_WHITE);
}

void renderDisplay() {
  if (!oledReady) return;
  selectOledBus();
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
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
  if (demoAlarm) {
    display.println(F("DEMO ALARM - TEST"));
    display.setCursor(0, 55);
    display.println(F("Switch to stop demo"));
  } else if (state == reminder::State::Error) {
    display.println(storageFault ? F("STORAGE ERROR") : F("RTC / TIME ERROR"));
    display.setCursor(0, 55);
    display.println(storageFault ? F("Alert needs save") : F("Use SET_TIME"));
  } else if (state == reminder::State::Alarm) {
    display.println(F("TAKE MEDICINE NOW"));
    display.setCursor(0, 55);
    display.println(F("Press switch"));
  } else if (state == reminder::State::Acknowledged) {
    display.println(F("Medicine Taken"));
    drawCheckMark(91, 40);
  } else {
    display.println(F("Next dose 08:00"));
    display.setCursor(0, 55);
    display.println(F("Waiting"));
  }
  display.display();
}

void stopBuzzer() {
  if constexpr (BUZZER_MODE == BuzzerMode::Passive) noTone(BUZZER_PIN);
  if constexpr (BUZZER_MODE == BuzzerMode::Active) digitalWrite(BUZZER_PIN, LOW);
  buzzerOn = false;
}

void setBuzzer(bool on) {
  if constexpr (BUZZER_MODE == BuzzerMode::Disabled) {
    (void)on;
  } else if constexpr (BUZZER_MODE == BuzzerMode::Passive) {
    if (on) tone(BUZZER_PIN, PASSIVE_TONE_HZ);
    else noTone(BUZZER_PIN);
    buzzerOn = on;
  } else {
    digitalWrite(BUZZER_PIN, on ? HIGH : LOW);
    buzzerOn = on;
  }
}

void stopAlarmIndicators() {
  setStatusLed(false);
  alarmLedOn = false;
  stopBuzzer();
}

void acknowledgeReminder() {
  const bool due = reminder::dueAtOrAfter(currentTime, ALARM_HOUR, ALARM_MINUTE);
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
  demoAlarm = false;
  stopAlarmIndicators();
  setStatusLed(true);
  Serial.println(F("Acknowledged and saved."));
  renderDisplay();
}

void scanI2C() {
  const uint8_t sdaPins[] = {OLED_SDA_PIN, RTC_SDA_PIN};
  const uint8_t sclPins[] = {OLED_SCL_PIN, RTC_SCL_PIN};
  const char *labels[] = {"OLED bus D2/D1", "RTC bus D7/D5"};
  for (uint8_t bus = 0; bus < 2; ++bus) {
    Wire.begin(sdaPins[bus], sclPins[bus]);
    Serial.printf("I2C scan (%s):\n", labels[bus]);
    uint8_t count = 0;
    for (uint8_t address = 1; address < 127; ++address) {
      if (probeI2C(address)) {
        Serial.print(F("  0x"));
        if (address < 16) Serial.print('0');
        Serial.println(address, HEX);
        ++count;
      }
      yield();
    }
    if (!count) Serial.println(F("  no devices found"));
  }
}

void printStatus() {
  Serial.print(F("State: "));
  Serial.println(stateName(state));
  Serial.print(F("RTC: "));
  if (rtcPresent && reminder::validDateTime(currentTime)) {
    Serial.printf("%04d-%02d-%02d %02d:%02d:%02d\n", currentTime.year,
        currentTime.month, currentTime.day, currentTime.hour,
        currentTime.minute, currentTime.second);
  } else Serial.println(F("unavailable or invalid"));
  Serial.printf("RTC time valid and set: %s\n", rtcTimeSet ? "yes" : "no");
  Serial.printf("RTC address 0x68: %s\n", rtcPresent ? "present" : "missing");
  Serial.printf("OLED: %s", oledReady ? "present at " : "missing");
  if (oledReady) Serial.printf("0x%02X\n", oledAddress);
  else Serial.println();
  Serial.printf("Acknowledged today: %s\n", acknowledgedToday ? "yes" : "no");
  Serial.printf("Saved acknowledgement date: %s\n", acknowledgedDate[0] ? acknowledgedDate : "none");
  Serial.printf("LittleFS: %s\n", storageReady ? "ready" : "error");
  Serial.printf("Acknowledgement storage fault: %s\n", storageFault ? "yes" : "no");
  Serial.printf("Buzzer: %s\n", BUZZER_MODE == BuzzerMode::Disabled ? "disabled" :
      BUZZER_MODE == BuzzerMode::Active ? "active" : "passive");
}

void printHelp() {
  Serial.println(F("Commands: HELP, STATUS, SCAN, SET_TIME YYYY-MM-DD HH:MM:SS,"));
  Serial.println(F("          ACKNOWLEDGE, TEST_LED, TEST_ALARM, STOP_TEST, TEST_BUZZER"));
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
  else if (!strncmp(line, "SET_TIME ", 9)) parseAndSetTime(line);
  else if (!strcmp(line, "TEST_LED")) {
    ledTestRunning = true;
    ledTestOn = false;
    ledTestTransitions = 0;
    lastLedTestAt = millis();
    Serial.println(F("LED test started."));
  } else if (!strcmp(line, "TEST_ALARM")) {
    demoAlarm = true;
    ledTestRunning = false;
    Serial.println(F("Demo alarm active; send STOP_TEST to stop without acknowledging."));
    renderDisplay();
  } else if (!strcmp(line, "STOP_TEST")) {
    demoAlarm = false;
    stopAlarmIndicators();
    Serial.println(F("Demo alarm stopped; reminder history unchanged."));
    renderDisplay();
  } else if (!strcmp(line, "ACKNOWLEDGE")) {
    refreshRtc(false);
    if (state == reminder::State::Alarm) acknowledgeReminder();
    else Serial.println(F("No due reminder to acknowledge."));
  } else if (!strcmp(line, "TEST_BUZZER")) {
    if (BUZZER_MODE == BuzzerMode::Disabled) {
      Serial.println(F("Buzzer disabled. Verify hardware and enable mode in include/config.h first."));
    } else {
      buzzerTestRunning = true;
      buzzerTestUntil = millis() + BUZZER_TEST_LENGTH_MS;
      setBuzzer(true);
      Serial.println(F("Buzzer test started for 1 second."));
    }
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
    Serial.println(F("ERROR: LittleFS mount failed; acknowledgements cannot be made persistent."));
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(STATUS_LED_PIN, OUTPUT);
  setStatusLed(false);
  if (ACK_SWITCH_ENABLED) pinMode(ACK_SWITCH_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  stopBuzzer();
  if (ACK_SWITCH_ENABLED)
    switchDebouncer.begin(digitalRead(ACK_SWITCH_PIN) == HIGH, millis(), DEBOUNCE_MS);
  initializeI2CDevices();
  initializeStorage();
  if (rtcPresent) refreshRtc(true);
  else state = reminder::State::Error;
  setStatusLed(state == reminder::State::Acknowledged);
  renderDisplay();
  Serial.println(F("Medicine reminder ready. Local RTC schedule: 08:00."));
  printHelp();
}

void updateTestModes(uint32_t now) {
  if (ledTestRunning && reminder::elapsed(now, lastLedTestAt, LED_TEST_STEP_MS)) {
    lastLedTestAt = now;
    ledTestOn = !ledTestOn;
    setStatusLed(ledTestOn);
    if (++ledTestTransitions >= 10) {
      ledTestRunning = false;
      setStatusLed(state == reminder::State::Acknowledged);
      Serial.println(F("LED test finished."));
    }
  }
  if (buzzerTestRunning && static_cast<int32_t>(now - buzzerTestUntil) >= 0) {
    buzzerTestRunning = false;
    stopBuzzer();
    Serial.println(F("Buzzer test finished."));
  }
  if (buzzerPulseRunning && static_cast<int32_t>(now - buzzerPulseUntil) >= 0) {
    buzzerPulseRunning = false;
    if (!buzzerTestRunning) stopBuzzer();
  }
}

void updateReminderOutputs(uint32_t now) {
  const bool realAlarm = state == reminder::State::Alarm ||
                         (storageFault && reminder::dueAtOrAfter(currentTime, ALARM_HOUR, ALARM_MINUTE) && !acknowledgedToday);
  if (demoAlarm || realAlarm) {
    if (reminder::elapsed(now, lastBlinkAt, BLINK_MS)) {
      lastBlinkAt = now;
      alarmLedOn = !alarmLedOn;
      if (!ledTestRunning) setStatusLed(alarmLedOn);
    }
    if (BUZZER_MODE != BuzzerMode::Disabled && reminder::elapsed(now, lastBeepAt, BEEP_PERIOD_MS)) {
      lastBeepAt = now;
      setBuzzer(true);
      // Buzzer pulse end is handled below without blocking.
      buzzerPulseUntil = now + BEEP_LENGTH_MS;
      buzzerPulseRunning = true;
    }
  } else {
    alarmLedOn = false;
    if (!ledTestRunning) setStatusLed(state == reminder::State::Acknowledged);
    if (!buzzerTestRunning) stopBuzzer();
  }
}

void loop() {
  pollSerial();
  const uint32_t now = millis();
  updateTestModes(now);

  if (reminder::elapsed(now, lastRtcCheckAt, RTC_CHECK_MS)) {
    lastRtcCheckAt = now;
    refreshRtc(false);
  }

  if (ACK_SWITCH_ENABLED && switchDebouncer.update(digitalRead(ACK_SWITCH_PIN) == HIGH, now)) {
    if (demoAlarm) {
      demoAlarm = false;
      stopAlarmIndicators();
      Serial.println(F("Demo alarm stopped; reminder history unchanged."));
      renderDisplay();
    } else if (state == reminder::State::Alarm) acknowledgeReminder();
  }

  updateReminderOutputs(now);
  if (reminder::elapsed(now, lastDisplayAt, DISPLAY_REFRESH_MS)) {
    lastDisplayAt = now;
    renderDisplay();
  }
}
