#pragma once

#include <stdint.h>

namespace reminder {

enum class State : uint8_t { Waiting, Alarm, Acknowledged, Error };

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

// A press is accepted only after a released state has been observed.
class SwitchDebouncer {
 public:
  void begin(bool isHigh, uint32_t now, uint32_t debounceMs) {
    rawHigh_ = stableHigh_ = isHigh;
    armed_ = isHigh;
    changedAt_ = now;
    debounceMs_ = debounceMs;
  }

  bool update(bool isHigh, uint32_t now) {
    if (isHigh != rawHigh_) {
      rawHigh_ = isHigh;
      changedAt_ = now;
    }
    if (rawHigh_ != stableHigh_ && elapsed(now, changedAt_, debounceMs_)) {
      stableHigh_ = rawHigh_;
      if (stableHigh_) {
        armed_ = true;
      } else if (armed_) {
        armed_ = false;
        return true;
      }
    }
    return false;
  }

 private:
  bool rawHigh_ = true;
  bool stableHigh_ = true;
  bool armed_ = false;
  uint32_t changedAt_ = 0;
  uint32_t debounceMs_ = 35;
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
