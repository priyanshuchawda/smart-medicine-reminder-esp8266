#include <assert.h>
#include <stdio.h>
#include "reminder.h"
#include "ui_logic.h"

using reminder::DateTimeParts;

static void testDailySchedule() {
  assert(!reminder::dueAtOrAfter({2026, 11, 28, 7, 59, 59}, 8, 0));
  assert(reminder::dueAtOrAfter({2026, 11, 28, 8, 0, 0}, 8, 0));
  assert(reminder::dueAtOrAfter({2026, 11, 28, 9, 0, 0}, 8, 0));
  assert(!reminder::mayAcknowledge(reminder::State::Waiting, false));
  assert(!reminder::mayAcknowledge(reminder::State::Waiting, true));
  assert(!reminder::mayAcknowledge(reminder::State::Alarm, false));
  assert(reminder::mayAcknowledge(reminder::State::Alarm, true));
}

static void testDateRolloverAndRestartRecovery() {
  DateTimeParts yesterday{2026, 11, 28, 9, 0, 0};
  DateTimeParts today{2026, 11, 29, 9, 0, 0};
  const bool ackStoredForYesterday = true;
  const bool acknowledgedToday = ackStoredForYesterday && reminder::sameDate(yesterday, today);
  assert(!acknowledgedToday);
  assert(reminder::deriveState(true, true, acknowledgedToday, true) == reminder::State::Alarm);
  assert(reminder::deriveState(true, true, true, true) == reminder::State::Acknowledged);
}

static void testDemoCountdownAcknowledgeReset() {
  reminder::DemoFlow demo;
  demo.start(100);
  assert(demo.state() == reminder::DemoState::Countdown);
  assert(demo.remainingSeconds(100) == 5);
  assert(!demo.update(5099));
  assert(demo.remainingSeconds(5099) == 1);
  assert(demo.update(5100));
  assert(demo.state() == reminder::DemoState::Alarm);
  assert(demo.acknowledge());
  assert(demo.state() == reminder::DemoState::Acknowledged);
  demo.reset();
  assert(demo.state() == reminder::DemoState::Idle);
}

static void testDemoCountdownMillisRollover() {
  reminder::DemoFlow demo;
  const uint32_t start = UINT32_MAX - 1000U;
  demo.start(start);
  assert(!demo.update(3998U));
  assert(demo.update(3999U));
  assert(demo.state() == reminder::DemoState::Alarm);
}

static void testPersistenceFailureIsError() {
  assert(reminder::deriveState(true, false, false, true) == reminder::State::Error);
  assert(reminder::deriveState(true, true, false, true) == reminder::State::Alarm);
}

static void testInvalidRtcAndCalendar() {
  assert(!reminder::validDateTime({2026, 2, 29, 8, 0, 0}));
  assert(reminder::validDateTime({2028, 2, 29, 8, 0, 0}));
  assert(!reminder::validDateTime({2026, 13, 1, 8, 0, 0}));
  assert(!reminder::validDateTime({2026, 11, 28, 24, 0, 0}));
  assert(reminder::deriveState(false, true, false, false) == reminder::State::Error);
}

static void testMillisRollover() {
  const uint32_t start = UINT32_MAX - 20;
  assert(!reminder::elapsed(5, start, 35));
  assert(reminder::elapsed(15, start, 35));
}

static void testMenuNavigationAndDraftIsolation() {
  using namespace reminder::ui;
  Controller ui;
  const Settings committed{8, 30};
  ui.open(committed, {2028, 1, 31, 9, 30, 0}, 100);
  assert(ui.screen() == Screen::Menu);
  assert(ui.handle(Gesture::SetTap, 110) == Action::None);
  assert(ui.screen() == Screen::Edit);
  assert(ui.editGroup() == EditGroup::Reminder);
  ui.handle(Gesture::ChangeTap, 120);
  assert(ui.draftSettings().reminderHour == 9);
  assert(committed.reminderHour == 8);
  ui.handle(Gesture::ChangeLong, 130);
  assert(ui.draftSettings().reminderHour == 8);
  assert(!ui.settingsChanged());
  ui.handle(Gesture::SetTap, 135);
  ui.handle(Gesture::ChangeTap, 137);
  assert(ui.draftSettings().reminderMinute == 31);
  assert(committed.reminderMinute == 30);
  assert(ui.handle(Gesture::SetLong, 140) == Action::Save);
  assert(ui.screen() == Screen::Home);
  assert(ui.settingsChanged());
}

static void testMenuBackCancelAndTimeout() {
  using namespace reminder::ui;
  Controller ui;
  ui.open({8, 0}, {2026, 11, 29, 10, 0, 0}, 0);
  ui.handle(Gesture::ChangeTap, 1);
  assert(ui.selectedItem() == MenuItem::SetClock);
  ui.handle(Gesture::ChangeLong, 2);
  assert(ui.selectedItem() == MenuItem::SetReminder);
  ui.handle(Gesture::ChangeTap, 3);
  assert(ui.selectedItem() == MenuItem::SetClock);
  ui.handle(Gesture::SetTap, 4);
  ui.handle(Gesture::ChangeTap, 5);
  assert(ui.draftClock().hour == 11);
  assert(ui.handle(Gesture::BothLong, 6) == Action::Cancel);
  assert(ui.screen() == Screen::Home);
  assert(!ui.settingsChanged());

  ui.open({8, 0}, {2026, 11, 29, 10, 0, 0}, UINT32_MAX - 1000U);
  assert(ui.tick(58998U) == Action::None);
  assert(ui.tick(58999U) == Action::Cancel);
  assert(ui.screen() == Screen::Home);
}

static void testHomeAcknowledgementAndTestMenuIsolation() {
  using namespace reminder::ui;
  Controller ui;
  assert(ui.handle(Gesture::SetTap, 1) == Action::Acknowledge);
  assert(ui.handle(Gesture::SetLong, 2) == Action::OpenSettings);
  ui.open({8, 0}, {2026, 11, 29, 10, 0, 0}, 3);
  ui.handle(Gesture::ChangeTap, 4);
  ui.handle(Gesture::ChangeTap, 5);
  ui.handle(Gesture::ChangeTap, 6);
  assert(ui.selectedItem() == MenuItem::TestReminder);
  assert(ui.handle(Gesture::SetTap, 7) == Action::Test);
  assert(ui.screen() == Screen::Menu);
  assert(!ui.settingsChanged());
  ui.handle(Gesture::ChangeTap, 8);
  assert(ui.selectedItem() == MenuItem::Exit);
  assert(ui.handle(Gesture::SetTap, 9) == Action::Save);
}

static void testEditorBackDoesNotCommit() {
  using namespace reminder::ui;
  Controller ui;
  ui.open({8, 0}, {2026, 11, 29, 10, 0, 0}, 0);
  ui.handle(Gesture::SetTap, 1);
  ui.handle(Gesture::ChangeTap, 2);
  ui.handle(Gesture::BothTap, 3);
  assert(ui.screen() == Screen::Menu);
  assert(ui.draftSettings().reminderHour == 9);
  assert(ui.settingsChanged());
}

static void testDateAndTimeWrapAndFreshRtcMerge() {
  using namespace reminder::ui;
  Controller ui;
  ui.open({8, 0}, {2026, 1, 31, 23, 59, 0}, 0);
  ui.handle(Gesture::ChangeTap, 1); // Set Clock menu item.
  ui.handle(Gesture::ChangeTap, 2); // Set Date menu item.
  ui.handle(Gesture::SetTap, 3);    // Enter date editor.
  ui.handle(Gesture::SetTap, 4);    // Month field.
  ui.handle(Gesture::ChangeTap, 5); // February clamps Jan 31 to Feb 28.
  assert(ui.draftClock().month == 2);
  assert(ui.draftClock().day == 28);
  ui.handle(Gesture::SetTap, 6);    // Day field.
  ui.handle(Gesture::ChangeTap, 7); // Feb 28 wraps to Feb 1.
  assert(ui.draftClock().day == 1);
  ui.handle(Gesture::SetLong, 8);
  const DateTimeParts live{2026, 3, 1, 12, 34, 56};
  const DateTimeParts dateOnly = mergeClock(live, ui.draftClock(), true, false);
  assert(dateOnly.year == 2026 && dateOnly.month == 2 && dateOnly.day == 1);
  assert(dateOnly.hour == 12 && dateOnly.minute == 34 && dateOnly.second == 56);

  const DateTimeParts timeOnly = mergeClock(live, {1999, 12, 31, 4, 5, 0}, false, true);
  assert(timeOnly.year == 2026 && timeOnly.month == 3 && timeOnly.day == 1);
  assert(timeOnly.hour == 4 && timeOnly.minute == 5 && timeOnly.second == 56);
}

static void testRevertingClockDraftDoesNotMarkItDirty() {
  using namespace reminder::ui;
  Controller ui;
  ui.open({8, 0}, {2026, 11, 29, 16, 20, 0}, 0);
  ui.handle(Gesture::ChangeTap, 1); // Clock.
  ui.handle(Gesture::SetTap, 2);    // Enter clock editor.
  ui.handle(Gesture::ChangeTap, 3); // +1 hour.
  ui.handle(Gesture::ChangeLong, 4); // -1 hour.
  assert(ui.draftClock().hour == 16);
  assert(!ui.timeChanged());
  assert(!ui.settingsChanged());
}

static void testLeapDayAndTimeWrap() {
  using namespace reminder::ui;
  Controller ui;
  ui.open({8, 0}, {2028, 2, 29, 23, 59, 0}, 0);
  ui.handle(Gesture::ChangeTap, 1); // Clock.
  ui.handle(Gesture::ChangeTap, 2); // Date.
  ui.handle(Gesture::SetTap, 3);    // Enter date.
  ui.handle(Gesture::ChangeTap, 4); // Increment year to 2029.
  assert(ui.draftClock().year == 2029);
  assert(ui.draftClock().day == 28);
  ui.handle(Gesture::SetTap, 5);    // Month.
  ui.handle(Gesture::SetTap, 6);    // Day.
  ui.handle(Gesture::ChangeLong, 7);
  assert(ui.draftClock().day == 27);
  assert(reminder::validDateTime(ui.draftClock()));

  Controller clockUi;
  clockUi.open({8, 0}, {2028, 2, 29, 23, 59, 0}, 0);
  clockUi.handle(Gesture::ChangeTap, 1);
  clockUi.handle(Gesture::SetTap, 2);
  clockUi.handle(Gesture::ChangeTap, 3);
  assert(clockUi.draftClock().hour == 0);
  clockUi.handle(Gesture::SetTap, 4);
  clockUi.handle(Gesture::ChangeLong, 5);
  assert(clockUi.draftClock().minute == 58);
}

static void testButtonDebounceLongAndChord() {
  using namespace reminder::ui;
  ButtonEvents buttons;
  Gesture out[4];
  assert(buttons.poll(0, false, false, out, 4) == 0);
  assert(buttons.poll(35, true, false, out, 4) == 0);
  assert(buttons.poll(70, true, false, out, 4) == 0);
  buttons.poll(105, false, false, out, 4);
  size_t count = buttons.poll(140, false, false, out, 4);
  assert(count == 1 && out[0] == Gesture::SetTap);

  buttons.reset();
  buttons.poll(0, false, false, out, 4);
  buttons.poll(35, true, false, out, 4);
  buttons.poll(70, true, false, out, 4);
  count = buttons.poll(905, true, false, out, 4);
  assert(count == 1 && out[0] == Gesture::SetLong);

  buttons.reset();
  buttons.poll(0, false, false, out, 4);
  buttons.poll(35, true, true, out, 4);
  buttons.poll(70, true, true, out, 4);
  count = buttons.poll(1100, true, true, out, 4);
  assert(count == 1 && out[0] == Gesture::BothLong);

  buttons.reset();
  buttons.poll(0, false, false, out, 4);
  buttons.poll(35, true, true, out, 4);
  buttons.poll(70, true, true, out, 4);
  buttons.poll(200, false, true, out, 4);
  count = buttons.poll(235, false, true, out, 4);
  assert(count == 1 && out[0] == Gesture::BothTap);
  buttons.poll(270, false, false, out, 4);
  count = buttons.poll(305, false, false, out, 4);
  assert(count == 0);

  buttons.reset();
  buttons.poll(0, false, false, out, 4);
  buttons.poll(35, false, true, out, 4);
  buttons.poll(70, false, true, out, 4);
  count = buttons.poll(870, false, true, out, 4);
  assert(count == 1 && out[0] == Gesture::ChangeLong);
  count = buttons.poll(1170, false, true, out, 4);
  assert(count == 1 && out[0] == Gesture::ChangeRepeat);
}

static void testSettingsRecordIntegrity() {
  using namespace reminder::ui;
  char record[40];
  uint32_t sequence = 0;
  Settings settings{8, 45};
  assert(encodeSettings(settings, 12, record, sizeof(record)));
  Settings decoded{};
  assert(decodeSettings(record, decoded, sequence));
  assert(sequence == 12 && decoded.reminderHour == 8 && decoded.reminderMinute == 45);
  record[2] = '9';
  assert(!decodeSettings(record, decoded, sequence));
}

struct FakeSettingsStorage {
  char slots[2][40]{};
  char temporary[40]{};
  bool present[2] = {false, false};
  bool tempPresent = false;
  bool failTempWrite = false;
  bool failReplace = false;
  unsigned writes = 0;

  bool readSlot(uint8_t slot, char *out, size_t capacity) {
    if (!present[slot] || strlen(slots[slot]) + 1 > capacity) return false;
    strcpy(out, slots[slot]);
    return true;
  }
  bool writeTemp(const char *record) {
    ++writes;
    if (failTempWrite) return false;
    strcpy(temporary, record);
    tempPresent = true;
    return true;
  }
  bool readTemp(char *out, size_t capacity) {
    if (!tempPresent || strlen(temporary) + 1 > capacity) return false;
    strcpy(out, temporary);
    return true;
  }
  bool replaceTemp(uint8_t slot) {
    if (failReplace) return false;
    strcpy(slots[slot], temporary);
    present[slot] = true;
    tempPresent = false;
    return true;
  }
};

static void testSettingsStoreFailureAndNoUnneededWrites() {
  using namespace reminder::ui;
  FakeSettingsStorage storage;
  Settings config{8, 0};
  uint32_t sequence = 0;
  int activeSlot = -1;
  assert(saveConfig(storage, config, sequence, activeSlot));
  assert(activeSlot == 0 && sequence == 1 && storage.writes == 1);
  assert(saveConfig(storage, config, sequence, activeSlot));
  assert(storage.writes == 1);

  Settings changed{9, 15};
  storage.failTempWrite = true;
  assert(!saveConfig(storage, changed, sequence, activeSlot));
  Settings recovered{};
  uint32_t recoveredSequence = 0;
  int recoveredSlot = -1;
  assert(loadConfig(storage, recovered, recoveredSequence, recoveredSlot));
  assert(recovered.reminderHour == 8 && recovered.reminderMinute == 0);

  storage.failTempWrite = false;
  storage.failReplace = true;
  assert(!saveConfig(storage, changed, sequence, activeSlot));
  assert(loadConfig(storage, recovered, recoveredSequence, recoveredSlot));
  assert(recovered.reminderHour == 8 && recovered.reminderMinute == 0);
}

int main() {
  testDailySchedule();
  testDateRolloverAndRestartRecovery();
  testDemoCountdownAcknowledgeReset();
  testDemoCountdownMillisRollover();
  testPersistenceFailureIsError();
  testInvalidRtcAndCalendar();
  testMillisRollover();
  testMenuNavigationAndDraftIsolation();
  testMenuBackCancelAndTimeout();
  testHomeAcknowledgementAndTestMenuIsolation();
  testEditorBackDoesNotCommit();
  testDateAndTimeWrapAndFreshRtcMerge();
  testRevertingClockDraftDoesNotMarkItDirty();
  testLeapDayAndTimeWrap();
  testButtonDebounceLongAndChord();
  testSettingsRecordIntegrity();
  testSettingsStoreFailureAndNoUnneededWrites();
  puts("All reminder logic tests passed.");
  return 0;
}
