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

int main() {
  testDailySchedule();
  testDateRolloverAndRestartRecovery();
  testDemoCountdownAcknowledgeReset();
  testDemoCountdownMillisRollover();
  testPersistenceFailureIsError();
  testInvalidRtcAndCalendar();
  testMillisRollover();
  puts("All reminder logic tests passed.");
  return 0;
}
