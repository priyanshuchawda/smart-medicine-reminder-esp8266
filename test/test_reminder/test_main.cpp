#include <assert.h>
#include <stdio.h>
#include "reminder.h"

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

static void testSwitchDebounceAndFreshPress() {
  reminder::SwitchDebouncer sw;
  sw.begin(true, 0, 35);
  assert(!sw.update(false, 1));
  assert(!sw.update(false, 34));
  assert(sw.update(false, 36));
  assert(!sw.update(false, 100));
  assert(!sw.update(true, 101));
  assert(!sw.update(true, 137));
  assert(!sw.update(false, 140));
  assert(sw.update(false, 176));
}

static void testHeldAtStartupDoesNotAcknowledge() {
  reminder::SwitchDebouncer sw;
  sw.begin(false, 0, 35);
  assert(!sw.update(false, 100));
  assert(!sw.update(true, 101));
  assert(!sw.update(true, 137));
  assert(!sw.update(false, 140));
  assert(sw.update(false, 176));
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

int main() {
  testDailySchedule();
  testDateRolloverAndRestartRecovery();
  testSwitchDebounceAndFreshPress();
  testHeldAtStartupDoesNotAcknowledge();
  testPersistenceFailureIsError();
  testInvalidRtcAndCalendar();
  testMillisRollover();
  puts("All reminder logic tests passed.");
  return 0;
}
