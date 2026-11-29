#include <Arduino.h>
#include <Wire.h>
#include <RTClib.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LittleFS.h>
#include <config.h>
#include <reminder.h>
#include <ui_logic.h>

constexpr uint8_t RTC_ADDRESS = 0x68;
constexpr uint8_t OLED_ADDRESS_1 = 0x3C;
constexpr uint8_t OLED_ADDRESS_2 = 0x3D;
constexpr uint32_t BLINK_MS = 500;
constexpr uint32_t RTC_CHECK_MS = 1000;
constexpr uint32_t TOAST_MS = 1800;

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
uint32_t lastLedTestAt = 0;
uint32_t demoStartedAt = 0;
uint32_t demoAcknowledgedAt = 0;
bool dateInitialized = false;
reminder::DateTimeParts currentTime{};
char currentDateKey[11] = {};
char acknowledgedDate[11] = {};
char serialBuffer[80] = {};
uint8_t serialLength = 0;
bool serialOverflow = false;
reminder::ui::Controller ui;
reminder::ui::ButtonEvents buttonEvents;
uint32_t settingsSequence = 0;
int settingsActiveSlot = -1;
char toastText[22] = {};
uint32_t toastUntil = 0;
uint32_t lastDrawnMinute = UINT32_MAX;
uint8_t lastDemoSecond = UINT8_MAX;
bool displayDirty = true;
bool simultaneousLedTest = false;
uint32_t simultaneousLedTestStarted = 0;

void renderDisplay();
void acknowledgeReminder();
bool refreshRtc(bool report);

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
  digitalWrite(ALARM_LED_PIN, on ? HIGH : LOW);
}

void setAckLed(bool on) {
  ackLedOn = on;
  digitalWrite(ACK_LED_PIN, on ? HIGH : LOW);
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

struct LittleFsSettingsStorage {
  bool readSlot(uint8_t slot, char *out, size_t capacity) {
    char path[16];
    snprintf(path, sizeof(path), "/settings.%u", slot);
    File file = LittleFS.open(path, "r");
    if (!file) return false;
    String text = file.readStringUntil('\n');
    file.close();
    if (text.length() + 1 > capacity) return false;
    text.toCharArray(out, capacity);
    return true;
  }

  bool writeTemp(const char *record) {
    if (LittleFS.exists("/settings.tmp")) LittleFS.remove("/settings.tmp");
    File file = LittleFS.open("/settings.tmp", "w");
    if (!file) return false;
    const size_t written = file.print(record);
    file.flush();
    file.close();
    return written == strlen(record);
  }

  bool readTemp(char *out, size_t capacity) {
    File file = LittleFS.open("/settings.tmp", "r");
    if (!file) return false;
    String text = file.readStringUntil('\n');
    file.close();
    if (text.length() + 1 > capacity) return false;
    text.toCharArray(out, capacity);
    return true;
  }

  bool replaceTemp(uint8_t slot) {
    char path[16];
    snprintf(path, sizeof(path), "/settings.%u", slot);
    if (LittleFS.exists(path) && !LittleFS.remove(path)) return false;
    return LittleFS.rename("/settings.tmp", path);
  }
};

LittleFsSettingsStorage settingsStorage;

bool loadSettings() {
  if (!storageReady) return false;
  reminder::ui::Settings loaded{};
  if (reminder::ui::loadConfig(settingsStorage, loaded,
                               settingsSequence, settingsActiveSlot)) {
    alarmHour = loaded.reminderHour;
    alarmMinute = loaded.reminderMinute;
    return true;
  }
  if (LittleFS.exists("/settings.0") || LittleFS.exists("/settings.1")) return false;
  // Migrate the original single-file format lazily, without writing flash at boot.
  File legacy = LittleFS.open("/settings.txt", "r");
  if (!legacy) return !LittleFS.exists("/settings.txt");
  const String line = legacy.readStringUntil('\n');
  legacy.close();
  int hour = -1, minute = -1;
  char extra;
  if (sscanf(line.c_str(), "%d %d %c", &hour, &minute, &extra) != 2 ||
      hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
  alarmHour = static_cast<uint8_t>(hour);
  alarmMinute = static_cast<uint8_t>(minute);
  return true;
}

bool saveSettings(reminder::ui::Settings requested) {
  if (!storageReady || !reminder::ui::validSettings(requested)) return false;
  if (requested.reminderHour == alarmHour && requested.reminderMinute == alarmMinute) return true;
  if (!reminder::ui::saveConfig(settingsStorage, requested,
                                settingsSequence, settingsActiveSlot)) return false;
  alarmHour = requested.reminderHour;
  alarmMinute = requested.reminderMinute;
  dateInitialized = false;
  refreshRtc(false);
  return true;
}

bool refreshRtc(bool report) {
  const reminder::State oldState = state;
  const bool oldTimeValid = rtcValidNow;
  const reminder::DateTimeParts oldTime = currentTime;
  selectRtcBus();
  rtcValidNow = false;
  if (!rtcPresent || !probeI2C(RTC_ADDRESS)) {
    state = reminder::State::Error;
    if (oldState != state || oldTimeValid) displayDirty = true;
    if (report) Serial.println(F("ERROR: DS3231 did not acknowledge at 0x68."));
    return false;
  }
  if (rtc.lostPower()) {
    rtcTimeSet = false;
    state = reminder::State::Error;
    if (oldState != state || oldTimeValid) displayDirty = true;
    if (report) Serial.println(F("ERROR: RTC lost power; set local time with SET_TIME."));
    return false;
  }
  rtcTimeSet = true;
  currentTime = fromRtc(rtc.now());
  if (!reminder::validDateTime(currentTime)) {
    state = reminder::State::Error;
    if (oldState != state || oldTimeValid) displayDirty = true;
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
  if (oldState != state || !oldTimeValid || oldTime.year != currentTime.year ||
      oldTime.month != currentTime.month || oldTime.day != currentTime.day ||
      oldTime.hour != currentTime.hour || oldTime.minute != currentTime.minute)
    displayDirty = true;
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
  static const char *menuLabels[reminder::ui::Controller::kMenuCount] = {
      "Set Reminder", "Set Clock", "Set Date", "Test Reminder", "Exit"};
  display.setTextSize(1);
  if (ui.screen() == reminder::ui::Screen::Menu) {
    const uint8_t selected = static_cast<uint8_t>(ui.selectedItem());
    const uint8_t first = selected == 0 ? 0 : (selected >= 4 ? 2 : selected - 1);
    display.setCursor(0, 0);
    display.printf("MENU %u/5", selected + 1);
    if (state == reminder::State::Alarm) {
      display.setCursor(55, 0);
      display.print('!');
    }
    display.setCursor(61, 0);
    display.print(F("BOTH=Cancel"));
    display.drawLine(0, 9, 127, 9, SSD1306_WHITE);
    for (uint8_t row = 0; row < 3; ++row) {
      const uint8_t i = first + row;
      const int y = 12 + row * 12;
      display.setCursor(0, y);
      if (i == selected) {
        display.fillRect(0, y - 1, 128, 10, SSD1306_WHITE);
        display.setTextColor(SSD1306_BLACK);
        display.print('>');
        display.println(menuLabels[i]);
        display.setTextColor(SSD1306_WHITE);
      } else {
        display.print(' ');
        display.println(menuLabels[i]);
      }
    }
    display.setCursor(0, 46);
    display.print(F("CHG:+  Hold:-  SET:OK"));
    display.setCursor(0, 55);
    display.print(F("Hold SET:Save"));
    return;
  }

  const reminder::ui::EditGroup group = ui.editGroup();
  const uint8_t field = ui.fieldIndex();
  const char *title = group == reminder::ui::EditGroup::Reminder ? "SET REMINDER" :
      (group == reminder::ui::EditGroup::Clock ? "SET CLOCK" : "SET DATE");
  const char *label = "";
  char value[12] = {};
  const reminder::ui::Settings draft = ui.draftSettings();
  const reminder::DateTimeParts clock = ui.draftClock();
  if (group == reminder::ui::EditGroup::Reminder) {
    label = field == 0 ? "Reminder hour" : "Reminder minute";
    snprintf(value, sizeof(value), "%02u", field == 0 ? draft.reminderHour : draft.reminderMinute);
  } else if (group == reminder::ui::EditGroup::Clock) {
    label = field == 0 ? "Clock hour" : "Clock minute";
    snprintf(value, sizeof(value), "%02d", field == 0 ? clock.hour : clock.minute);
  } else {
    label = field == 0 ? "Year" : (field == 1 ? "Month" : "Day");
    const int number = field == 0 ? clock.year : (field == 1 ? clock.month : clock.day);
    snprintf(value, sizeof(value), field == 0 ? "%04d" : "%02d", number);
  }
  display.setCursor(0, 0);
  display.print(title);
  display.printf(" %u/%u", field + 1,
      group == reminder::ui::EditGroup::Date ? 3 : 2);
  if (state == reminder::State::Alarm) {
    display.setCursor(100, 0);
    display.print(F("DUE"));
  }
  display.drawLine(0, 9, 127, 9, SSD1306_WHITE);
  display.setCursor(0, 13);
  display.println(label);
  display.fillRect(0, 23, 70, 21, SSD1306_WHITE);
  display.setTextColor(SSD1306_BLACK);
  display.setTextSize(2);
  display.setCursor(4, 25);
  display.print(value);
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 46);
  display.println(F("SET:Next  CHANGE:+"));
  display.setCursor(0, 56);
  display.println(F("Hold CHG:- Both:Back"));
}

void showToast(const char *message) {
  strncpy(toastText, message, sizeof(toastText) - 1);
  toastText[sizeof(toastText) - 1] = '\0';
  toastUntil = millis() + TOAST_MS;
  displayDirty = true;
}

void applySettingsDraft() {
  const reminder::ui::Settings requested = ui.draftSettings();
  const bool scheduleChanged = requested.reminderHour != alarmHour ||
      requested.reminderMinute != alarmMinute;
  const bool clockChanged = ui.dateChanged() || ui.timeChanged();
  if (scheduleChanged && !saveSettings(requested)) {
    ui.cancel();
    storageFault = true;
    Serial.println(F("ERROR: settings save failed; previous configuration retained."));
    showToast("Save error");
    return;
  }

  if (clockChanged && rtcPresent) {
    const reminder::DateTimeParts draft = ui.draftClock();
    const bool liveClockValid = !rtc.lostPower() && rtcValidNow &&
        reminder::validDateTime(currentTime);
    const reminder::DateTimeParts live = liveClockValid ? fromRtc(rtc.now()) : draft;
    const reminder::DateTimeParts merged = reminder::ui::mergeClock(
        live, draft, ui.dateChanged(), ui.timeChanged());
    if (!reminder::validDateTime(merged)) {
      ui.cancel();
      Serial.println(F("ERROR: edited RTC date/time is invalid."));
      showToast("Clock error");
      return;
    }
    selectRtcBus();
    rtc.adjust(DateTime(merged.year, merged.month, merged.day,
                        merged.hour, merged.minute, merged.second));
    rtcTimeSet = true;
    dateInitialized = false;
    if (!refreshRtc(true)) {
      Serial.println(F("ERROR: RTC update could not be verified."));
      showToast("Clock error");
      return;
    }
  }

  ui.acceptSave();
  storageFault = false;
  Serial.println(F("Settings saved."));
  showToast("Saved");
}

void acknowledgeDemoFromButton() {
  if (!demo.acknowledge()) return;
  demoAcknowledgedAt = millis();
  demoLedOn = false;
  setAlarmLed(false);
  setAckLed(true);
  setBuiltinLed(true);
  Serial.println(F("Demo acknowledged; real medication history unchanged."));
  displayDirty = true;
}

void applyUiAction(reminder::ui::Action action, uint32_t now) {
  using reminder::ui::Action;
  switch (action) {
    case Action::None: break;
    case Action::OpenSettings: {
      const reminder::DateTimeParts clock = rtcValidNow ? currentTime :
          fromRtc(DateTime(__DATE__, __TIME__));
      ui.open({alarmHour, alarmMinute}, clock, now);
      toastText[0] = '\0';
      Serial.println(F("Settings menu opened."));
      displayDirty = true;
      break;
    }
    case Action::Acknowledge:
      if (demo.state() == reminder::DemoState::Alarm) acknowledgeDemoFromButton();
      else if (demo.state() == reminder::DemoState::Countdown)
        Serial.println(F("Demo is counting down; wait for the alarm."));
      else if (state == reminder::State::Alarm) acknowledgeReminder();
      else showToast("No dose due");
      break;
    case Action::Save: applySettingsDraft(); break;
    case Action::Cancel:
      demo.reset();
      Serial.println(F("Settings cancelled; unsaved edits discarded."));
      showToast("Cancelled");
      break;
    case Action::Test:
      demo.start(now);
      demoStartedAt = now;
      demoAcknowledgedAt = 0;
      demoLedOn = false;
      lastDemoSecond = UINT8_MAX;
      Serial.println(F("Test reminder started; real reminder history is unchanged."));
      displayDirty = true;
      break;
    case Action::HomePage: displayDirty = true; break;
  }
}

void handleGesture(reminder::ui::Gesture gesture, uint32_t now) {
  using reminder::ui::Action;
  using reminder::ui::Gesture;
  if (gesture == Gesture::SetTap || gesture == Gesture::SetLong)
    Serial.println(gesture == Gesture::SetTap ? F("BUTTON SET tap") : F("BUTTON SET long"));
  else if (gesture == Gesture::ChangeTap || gesture == Gesture::ChangeLong ||
           gesture == Gesture::ChangeRepeat)
    Serial.println(F("BUTTON CHANGE gesture"));
  else Serial.println(F("BUTTONS chord gesture"));

  if (demo.state() == reminder::DemoState::Alarm && gesture == Gesture::SetTap) {
    acknowledgeDemoFromButton();
    return;
  }
  if (demo.state() == reminder::DemoState::Countdown && gesture == Gesture::SetTap) {
    Serial.println(F("Demo countdown active; wait before acknowledging."));
    return;
  }
  if (ui.screen() != reminder::ui::Screen::Home &&
      state == reminder::State::Alarm && demo.state() == reminder::DemoState::Idle &&
      gesture == Gesture::SetTap) {
    ui.cancel();
    showToast("Dose due - home");
    return;
  }
  const Action action = ui.handle(gesture, now);
  applyUiAction(action, now);
  if (action == Action::None) displayDirty = true;
}

void pollButtons(uint32_t now) {
  reminder::ui::Gesture events[4];
  const size_t count = buttonEvents.poll(now,
      digitalRead(SET_BUTTON_PIN) == LOW,
      digitalRead(CHANGE_BUTTON_PIN) == LOW, events, 4);
  for (size_t i = 0; i < count; ++i) handleGesture(events[i], now);
}

void renderDisplay() {
  if (!oledReady) return;
  selectOledBus();
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  if (demo.state() != reminder::DemoState::Idle) {
    renderDemoDisplay();
  } else if (ui.screen() != reminder::ui::Screen::Home) {
    renderSettingsDisplay();
  } else {
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println(F("SMART MEDICINE"));
    if (state == reminder::State::Alarm) {
      display.setCursor(116, 0);
      display.print('!');
    }
    display.drawLine(0, 9, 127, 9, SSD1306_WHITE);
    if (!ui.homePage()) {
      display.setTextSize(3);
      display.setCursor(0, 13);
      if (!rtcValidNow) display.print(F("--:--"));
      else display.printf("%02d:%02d", currentTime.hour, currentTime.minute);
      display.setTextSize(1);
      display.setCursor(0, 39);
      if (rtcValidNow)
        display.printf("%04d-%02d-%02d", currentTime.year, currentTime.month, currentTime.day);
      else display.print(F("RTC time unavailable"));
      display.setCursor(0, 49);
      display.printf("Reminder %02u:%02u", alarmHour, alarmMinute);
      display.setCursor(0, 56);
      if (state == reminder::State::Error)
        display.print(storageFault ? F("STORAGE ERROR") : F("RTC ERROR"));
      else if (state == reminder::State::Alarm) display.print(F("DUE - SET=Taken"));
      else if (state == reminder::State::Acknowledged) display.print(F("Taken today"));
      else display.print(F("SET:Menu  CHANGE:Info"));
    } else {
      display.setCursor(0, 16);
      display.print(F("RTC DS3231: "));
      display.println(rtcValidNow ? F("OK") : F("ERROR"));
      display.setCursor(0, 28);
      display.print(F("OLED SSD1306: "));
      display.println(oledReady ? F("OK") : F("ERROR"));
      display.setCursor(0, 40);
      display.printf("Daily dose: %02u:%02u", alarmHour, alarmMinute);
      display.setCursor(0, 56);
      display.print(F("SET=Ack/Menu  CHG=Home"));
    }
  }
  if (toastText[0] && static_cast<int32_t>(millis() - toastUntil) < 0) {
    display.fillRect(0, 53, 128, 11, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setTextSize(1);
    display.setCursor(2, 54);
    display.print(toastText);
  }
  display.display();
  displayDirty = false;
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
  Serial.println(F("          EXIT_DEMO, TEST_LED, TEST_BOTH_LEDS, CLEAR_ACK."));
  Serial.println(F("SET/CHANGE buttons open and navigate local settings."));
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
      const reminder::ui::Settings requested{
          static_cast<uint8_t>(hour), static_cast<uint8_t>(minute)};
      if (!saveSettings(requested)) Serial.println(F("ERROR: could not save reminder time."));
      else {
        Serial.printf("Reminder time saved: %02u:%02u\n", alarmHour, alarmMinute);
        showToast("Saved");
        renderDisplay();
      }
    }
  }
  else if (!strcmp(line, "DEMO") || !strcmp(line, "RESET_DEMO")) {
    demo.start(millis());
    demoStartedAt = millis();
    demoAcknowledgedAt = 0;
    demoLedOn = false;
    setAlarmLed(false);
    setAckLed(false);
    setBuiltinLed(false);
    lastDemoSecond = UINT8_MAX;
    Serial.println(F("Demo started: Medicine / Time: 8:00 AM; alarm begins in 5 seconds."));
    displayDirty = true;
    renderDisplay();
  } else if (!strcmp(line, "EXIT_DEMO")) {
    demo.reset();
    demoLedOn = false;
    setAlarmLed(false);
    setAckLed(false);
    setBuiltinLed(state == reminder::State::Acknowledged);
    Serial.println(F("Demo ended; live reminder state restored."));
    displayDirty = true;
    renderDisplay();
  } else if (!strcmp(line, "ACKNOWLEDGE")) {
    if (demo.state() == reminder::DemoState::Alarm) {
      demo.acknowledge();
      demoAcknowledgedAt = millis();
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
    simultaneousLedTest = false;
    ledTestRunning = true;
    ledTestTransitions = 0;
    lastLedTestAt = millis();
    setAlarmLed(false);
    setAckLed(false);
    Serial.println(F("External LED test started: alternates D6 red and D0 green."));
  } else if (!strcmp(line, "TEST_BOTH_LEDS")) {
    ledTestRunning = false;
    simultaneousLedTest = true;
    simultaneousLedTestStarted = millis();
    Serial.println(F("Both LEDs on for 1 second; each must have its own series resistor."));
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
    displayDirty = true;
  }
  if (demo.state() == reminder::DemoState::Countdown) {
    const uint8_t second = demo.remainingSeconds(now);
    if (second != lastDemoSecond) {
      lastDemoSecond = second;
      displayDirty = true;
    }
  } else if (demo.state() == reminder::DemoState::Alarm &&
             reminder::elapsed(now, demoStartedAt, 60000)) {
    demo.reset();
    demoLedOn = false;
    setAlarmLed(false);
    displayDirty = true;
    Serial.println(F("Demo alarm timed out; live reminder restored."));
  } else if (demo.state() == reminder::DemoState::Acknowledged &&
             reminder::elapsed(now, demoAcknowledgedAt, 5000)) {
    demo.reset();
    setAckLed(false);
    setBuiltinLed(state == reminder::State::Acknowledged);
    displayDirty = true;
    Serial.println(F("Demo complete; returning to menu."));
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
  if (simultaneousLedTest) {
    if (reminder::elapsed(now, simultaneousLedTestStarted, 1000)) {
      simultaneousLedTest = false;
      setAlarmLed(false);
      setAckLed(false);
      Serial.println(F("Both LED test finished."));
    } else {
      setAlarmLed(true);
      setAckLed(true);
    }
    return;
  }
  if (ledTestRunning) {
    setBuiltinLed(state == reminder::State::Acknowledged);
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
  const reminder::ui::Action timeout = ui.tick(now);
  if (timeout == reminder::ui::Action::Cancel) {
    demo.reset();
    showToast("Timed out");
    Serial.println(F("Settings timed out; unsaved edits discarded."));
  }
  if (reminder::elapsed(now, lastRtcCheckAt, RTC_CHECK_MS)) {
    lastRtcCheckAt = now;
    refreshRtc(false);
  }
  updateAlarmLeds(now);
  if (toastText[0] && static_cast<int32_t>(now - toastUntil) >= 0) {
    toastText[0] = '\0';
    displayDirty = true;
  }
  if (displayDirty) {
    renderDisplay();
  }
}
