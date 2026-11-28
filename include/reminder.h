#pragma once

#include <stdint.h>

namespace reminder {

enum class State : uint8_t { Waiting, Alarm, Acknowledged, Error };
enum class DemoState : uint8_t { Idle, Countdown, Alarm, Acknowledged };

struct DateTimeParts {
  int year;
  int month;
  int day;
  int hour;
  int minute;
  int second;
};

inline bool leapYear(int year) {
  return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

inline bool validDateTime(const DateTimeParts &t) {
  if (t.year < 2000 || t.year > 2099 || t.month < 1 || t.month > 12 ||
      t.hour < 0 || t.hour > 23 || t.minute < 0 || t.minute > 59 ||
      t.second < 0 || t.second > 59) return false;
  static const uint8_t daysInMonth[] = {31, 28, 31, 30, 31, 30,
                                        31, 31, 30, 31, 30, 31};
  int maxDay = daysInMonth[t.month - 1];
  if (t.month == 2 && leapYear(t.year)) ++maxDay;
  return t.day >= 1 && t.day <= maxDay;
}

inline bool dueAtOrAfter(const DateTimeParts &t, int hour, int minute) {
  return t.hour > hour || (t.hour == hour && t.minute >= minute);
}

inline bool sameDate(const DateTimeParts &a, const DateTimeParts &b) {
  return a.year == b.year && a.month == b.month && a.day == b.day;
}

inline bool elapsed(uint32_t now, uint32_t since, uint32_t interval) {
  return static_cast<uint32_t>(now - since) >= interval;
}

class DemoFlow {
 public:
  static constexpr uint32_t kCountdownMs = 5000;

  void start(uint32_t now) {
    state_ = DemoState::Countdown;
    startedAt_ = now;
  }

  bool update(uint32_t now) {
    if (state_ == DemoState::Countdown && elapsed(now, startedAt_, kCountdownMs)) {
      state_ = DemoState::Alarm;
      return true;
    }
    return false;
  }

  bool acknowledge() {
    if (state_ != DemoState::Alarm) return false;
    state_ = DemoState::Acknowledged;
    return true;
  }

  void reset() { state_ = DemoState::Idle; }
  DemoState state() const { return state_; }

  uint8_t remainingSeconds(uint32_t now) const {
    if (state_ != DemoState::Countdown) return 0;
    const uint32_t passed = now - startedAt_;
    if (passed >= kCountdownMs) return 0;
    const uint32_t remaining = kCountdownMs - passed;
    return static_cast<uint8_t>((remaining + 999U) / 1000U);
  }

 private:
  DemoState state_ = DemoState::Idle;
  uint32_t startedAt_ = 0;
};

inline State deriveState(bool rtcValid, bool storageReady, bool acknowledged,
                         bool due) {
  if (!rtcValid || !storageReady) return State::Error;
  if (acknowledged) return State::Acknowledged;
  return due ? State::Alarm : State::Waiting;
}

inline bool mayAcknowledge(State state, bool due) {
  return state == State::Alarm && due;
}

}  // namespace reminder
