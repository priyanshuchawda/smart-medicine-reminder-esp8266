#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "reminder.h"

namespace reminder::ui {

struct Settings {
  uint8_t reminderHour;
  uint8_t reminderMinute;
};

enum class Screen : uint8_t { Home, Menu, Edit };
enum class MenuItem : uint8_t { SetReminder, SetClock, SetDate, TestReminder, Exit };
enum class EditGroup : uint8_t { None, Reminder, Clock, Date };
enum class Gesture : uint8_t {
  SetTap, SetLong, ChangeTap, ChangeLong, ChangeRepeat, BothTap, BothLong
};
enum class Action : uint8_t { None, OpenSettings, Acknowledge, Save, Cancel, Test, HomePage };

inline uint8_t daysInMonth(int year, int month) {
  static const uint8_t days[] = {31, 28, 31, 30, 31, 30,
                                 31, 31, 30, 31, 30, 31};
  if (month < 1 || month > 12) return 0;
  if (month == 2 && leapYear(year)) return 29;
  return days[month - 1];
}

inline DateTimeParts mergeClock(const DateTimeParts &live,
                                const DateTimeParts &draft,
                                bool dateChanged, bool timeChanged) {
  DateTimeParts merged = live;
  if (dateChanged) {
    merged.year = draft.year;
    merged.month = draft.month;
    merged.day = draft.day;
  }
  if (timeChanged) {
    merged.hour = draft.hour;
    merged.minute = draft.minute;
  }
  return merged;
}

class Controller {
 public:
  static constexpr uint32_t kInactivityMs = 60000;
  static constexpr uint8_t kMenuCount = 5;

  Action handle(Gesture gesture, uint32_t now) {
    if (screen_ != Screen::Home) lastActivity_ = now;
    if (gesture == Gesture::BothLong && screen_ != Screen::Home) return cancel();

    if (screen_ == Screen::Home) {
      if (gesture == Gesture::SetTap) return Action::Acknowledge;
      if (gesture == Gesture::SetLong) return Action::OpenSettings;
      if (gesture == Gesture::ChangeTap) {
        homePage_ = !homePage_;
        return Action::HomePage;
      }
      if (gesture == Gesture::ChangeLong) {
        homePage_ = false;
        return Action::HomePage;
      }
      return Action::None;
    }

    if (screen_ == Screen::Menu) {
      if (gesture == Gesture::SetLong) return saveAndExit();
      if (gesture == Gesture::ChangeTap) {
        selected_ = static_cast<MenuItem>((static_cast<uint8_t>(selected_) + 1) % kMenuCount);
      } else if (gesture == Gesture::ChangeLong) {
        selected_ = static_cast<MenuItem>((static_cast<uint8_t>(selected_) + kMenuCount - 1) % kMenuCount);
      } else if (gesture == Gesture::SetTap) {
        switch (selected_) {
          case MenuItem::SetReminder: beginEdit(EditGroup::Reminder); break;
          case MenuItem::SetClock: beginEdit(EditGroup::Clock); break;
          case MenuItem::SetDate: beginEdit(EditGroup::Date); break;
          case MenuItem::TestReminder: return Action::Test;
          case MenuItem::Exit: return saveAndExit();
        }
      }
      return Action::None;
    }

    if (gesture == Gesture::SetLong) return saveAndExit();
    if (gesture == Gesture::SetTap) {
      if (++field_ >= fieldCount()) {
        screen_ = Screen::Menu;
        group_ = EditGroup::None;
        field_ = 0;
      }
    } else if (gesture == Gesture::ChangeTap) {
      changeValue(1);
    } else if (gesture == Gesture::ChangeLong || gesture == Gesture::ChangeRepeat) {
      changeValue(-1);
    } else if (gesture == Gesture::BothTap) {
      if (field_ > 0) --field_;
      else {
        screen_ = Screen::Menu;
        group_ = EditGroup::None;
      }
    }
    return Action::None;
  }

  void open(Settings committed, DateTimeParts clock, uint32_t now) {
    committed_ = committed;
    draft_ = committed;
    draftClock_ = clock;
    originalClock_ = clock;
    selected_ = MenuItem::SetReminder;
    group_ = EditGroup::None;
    field_ = 0;
    screen_ = Screen::Menu;
    homePage_ = false;
    lastActivity_ = now;
  }

  Action tick(uint32_t now) {
    if (screen_ != Screen::Home && elapsed(now, lastActivity_, kInactivityMs)) return cancel();
    return Action::None;
  }

  Action cancel() {
    draft_ = committed_;
    draftClock_ = originalClock_;
    screen_ = Screen::Home;
    group_ = EditGroup::None;
    field_ = 0;
    return Action::Cancel;
  }

  void acceptSave() {
    committed_ = draft_;
    originalClock_ = draftClock_;
  }

  Screen screen() const { return screen_; }
  MenuItem selectedItem() const { return selected_; }
  EditGroup editGroup() const { return group_; }
  uint8_t fieldIndex() const { return field_; }
  Settings draftSettings() const { return draft_; }
  DateTimeParts draftClock() const { return draftClock_; }
  bool dateChanged() const {
    return draftClock_.year != originalClock_.year ||
        draftClock_.month != originalClock_.month || draftClock_.day != originalClock_.day;
  }
  bool timeChanged() const {
    return draftClock_.hour != originalClock_.hour ||
        draftClock_.minute != originalClock_.minute;
  }
  bool settingsChanged() const {
    return draft_.reminderHour != committed_.reminderHour ||
        draft_.reminderMinute != committed_.reminderMinute || dateChanged() || timeChanged();
  }
  bool homePage() const { return homePage_; }

 private:
  Action saveAndExit() {
    screen_ = Screen::Home;
    group_ = EditGroup::None;
    field_ = 0;
    return Action::Save;
  }

  void beginEdit(EditGroup group) {
    group_ = group;
    field_ = 0;
    screen_ = Screen::Edit;
  }

  uint8_t fieldCount() const {
    if (group_ == EditGroup::Reminder || group_ == EditGroup::Clock) return 2;
    return group_ == EditGroup::Date ? 3 : 0;
  }

  void changeValue(int direction) {
    if (group_ == EditGroup::Reminder) {
      if (field_ == 0) draft_.reminderHour = static_cast<uint8_t>((draft_.reminderHour + 24 + direction) % 24);
      else draft_.reminderMinute = static_cast<uint8_t>((draft_.reminderMinute + 60 + direction) % 60);
      return;
    }
    if (group_ == EditGroup::Clock) {
      if (field_ == 0) draftClock_.hour = (draftClock_.hour + 24 + direction) % 24;
      else draftClock_.minute = (draftClock_.minute + 60 + direction) % 60;
      return;
    }

    if (group_ != EditGroup::Date) return;
    if (field_ == 0) {
      draftClock_.year += direction;
      if (draftClock_.year > 2099) draftClock_.year = 2000;
      if (draftClock_.year < 2000) draftClock_.year = 2099;
    } else if (field_ == 1) {
      draftClock_.month = static_cast<int>((draftClock_.month - 1 + 12 + direction) % 12) + 1;
    } else {
      const uint8_t maxDay = daysInMonth(draftClock_.year, draftClock_.month);
      draftClock_.day = draftClock_.day + direction;
      if (draftClock_.day > maxDay) draftClock_.day = 1;
      if (draftClock_.day < 1) draftClock_.day = maxDay;
    }
    const uint8_t maxDay = daysInMonth(draftClock_.year, draftClock_.month);
    if (draftClock_.day > maxDay) draftClock_.day = maxDay;
  }

  Settings committed_{8, 0};
  Settings draft_{8, 0};
  DateTimeParts draftClock_{2000, 1, 1, 0, 0, 0};
  DateTimeParts originalClock_{2000, 1, 1, 0, 0, 0};
  Screen screen_ = Screen::Home;
  MenuItem selected_ = MenuItem::SetReminder;
  EditGroup group_ = EditGroup::None;
  uint8_t field_ = 0;
  uint32_t lastActivity_ = 0;
  bool homePage_ = false;
};

class ButtonEvents {
 public:
  static constexpr uint32_t kDebounceMs = 35;
  static constexpr uint32_t kLongPressMs = 800;
  static constexpr uint32_t kCancelChordMs = 1000;

  size_t poll(uint32_t now, bool setDown, bool changeDown,
              Gesture *out, size_t capacity) {
    size_t count = 0;
    const bool setEdge = update(set_, now, setDown);
    const bool changeEdge = update(change_, now, changeDown);

    if (set_.down && change_.down) {
      if (!chord_) {
        chord_ = true;
        chordStart_ = set_.pressedAt > change_.pressedAt ? set_.pressedAt : change_.pressedAt;
        chordCancelled_ = false;
      }
      set_.suppressed = true;
      change_.suppressed = true;
      set_.pressPending = false;
      change_.pressPending = false;
      set_.longSent = true;
      change_.longSent = true;
      if (!chordCancelled_ && elapsed(now, chordStart_, kCancelChordMs)) {
        emit(out, capacity, count, Gesture::BothLong);
        chordCancelled_ = true;
      }
      return count;
    }

    if (chord_) {
      if (setEdge || changeEdge) {
        if (!chordCancelled_) emit(out, capacity, count, Gesture::BothTap);
        chord_ = false;
        set_.suppressed = true;
        change_.suppressed = true;
      }
      return count;
    }

    processSingle(set_, true, now, out, capacity, count);
    processSingle(change_, false, now, out, capacity, count);
    return count;
  }

  void reset() { *this = ButtonEvents{}; }

 private:
  struct State {
    bool rawDown = false;
    bool down = false;
    bool suppressed = false;
    bool longSent = false;
    bool pressPending = false;
    uint32_t rawChangedAt = 0;
    uint32_t pressedAt = 0;
    uint32_t lastRepeatAt = 0;
  };

  static void emit(Gesture *out, size_t capacity, size_t &count, Gesture value) {
    if (count < capacity) out[count++] = value;
  }

  static bool update(State &state, uint32_t now, bool sampleDown) {
    if (state.rawDown != sampleDown) {
      state.rawDown = sampleDown;
      state.rawChangedAt = now;
    }
    if (state.rawDown == state.down || !elapsed(now, state.rawChangedAt, kDebounceMs)) return false;
    state.down = state.rawDown;
    if (state.down) {
      state.pressedAt = now;
      state.lastRepeatAt = now;
      state.longSent = false;
      state.pressPending = true;
      state.suppressed = false;
    }
    return true;
  }

  static void processSingle(State &state, bool isSet, uint32_t now,
                            Gesture *out, size_t capacity, size_t &count) {
    if (state.suppressed) {
      if (!state.down) state.suppressed = false;
      return;
    }
    if (state.down) {
      const uint32_t held = now - state.pressedAt;
      if (!state.longSent && elapsed(now, state.pressedAt, kLongPressMs)) {
        state.longSent = true;
        state.lastRepeatAt = now;
        emit(out, capacity, count, isSet ? Gesture::SetLong : Gesture::ChangeLong);
      } else if (!isSet && state.longSent) {
        const uint32_t repeatMs = held >= 3000 ? 100 : (held >= 1600 ? 180 : 300);
        if (elapsed(now, state.lastRepeatAt, repeatMs)) {
          state.lastRepeatAt = now;
          emit(out, capacity, count, Gesture::ChangeRepeat);
        }
      }
    } else if (state.pressPending) {
      if (!state.longSent) emit(out, capacity, count, isSet ? Gesture::SetTap : Gesture::ChangeTap);
      state.pressPending = false;
      state.longSent = false;
      state.pressedAt = 0;
    }
  }

  State set_{};
  State change_{};
  bool chord_ = false;
  bool chordCancelled_ = false;
  uint32_t chordStart_ = 0;
};

inline uint16_t settingsCrc16(const char *text, size_t length) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < length; ++i) {
    crc ^= static_cast<uint16_t>(static_cast<uint8_t>(text[i])) << 8;
    for (uint8_t bit = 0; bit < 8; ++bit)
      crc = (crc & 0x8000) ? static_cast<uint16_t>((crc << 1) ^ 0x1021) : static_cast<uint16_t>(crc << 1);
  }
  return crc;
}

inline bool validSettings(Settings settings) {
  return settings.reminderHour < 24 && settings.reminderMinute < 60;
}

inline bool encodeSettings(Settings settings, uint32_t sequence,
                           char *out, size_t capacity) {
  if (!validSettings(settings) || capacity < 16) return false;
  const int prefix = snprintf(out, capacity, "%lu,%u,%u",
      static_cast<unsigned long>(sequence), settings.reminderHour, settings.reminderMinute);
  if (prefix < 0 || static_cast<size_t>(prefix) + 6 >= capacity) return false;
  const uint16_t crc = settingsCrc16(out, static_cast<size_t>(prefix));
  snprintf(out + prefix, capacity - static_cast<size_t>(prefix), ",%04X\n", crc);
  return true;
}

inline bool decodeSettings(const char *record, Settings &settings, uint32_t &sequence) {
  char prefix[32];
  const size_t length = strlen(record);
  if (!length || length >= sizeof(prefix)) return false;
  strcpy(prefix, record);
  char *crcText = strrchr(prefix, ',');
  if (!crcText) return false;
  *crcText++ = '\0';
  char *newline = strpbrk(crcText, "\r\n");
  if (newline) *newline = '\0';
  char *end = nullptr;
  const unsigned long storedCrc = strtoul(crcText, &end, 16);
  if (!end || *end || storedCrc > 0xFFFF ||
      settingsCrc16(prefix, strlen(prefix)) != storedCrc) return false;
  unsigned long seq;
  unsigned hour, minute;
  char extra;
  if (sscanf(prefix, "%lu,%u,%u%c", &seq, &hour, &minute, &extra) != 3 ||
      seq > UINT32_MAX || hour > 23 || minute > 59) return false;
  sequence = static_cast<uint32_t>(seq);
  settings = {static_cast<uint8_t>(hour), static_cast<uint8_t>(minute)};
  return true;
}

template <typename Storage>
bool loadConfig(Storage &storage, Settings &settings, uint32_t &sequence, int &activeSlot) {
  char record[48];
  Settings candidate[2]{};
  uint32_t seq[2]{};
  bool valid[2] = {false, false};
  for (uint8_t slot = 0; slot < 2; ++slot)
    valid[slot] = storage.readSlot(slot, record, sizeof(record)) &&
                  decodeSettings(record, candidate[slot], seq[slot]);
  if (!valid[0] && !valid[1]) return false;
  activeSlot = !valid[0] ? 1 : (!valid[1] ? 0 :
      (static_cast<int32_t>(seq[1] - seq[0]) > 0 ? 1 : 0));
  settings = candidate[activeSlot];
  sequence = seq[activeSlot];
  return true;
}

template <typename Storage>
bool saveConfig(Storage &storage, Settings requested, uint32_t &sequence, int &activeSlot) {
  if (!validSettings(requested)) return false;
  Settings current{};
  uint32_t currentSequence = 0;
  int currentSlot = -1;
  if (loadConfig(storage, current, currentSequence, currentSlot) &&
      current.reminderHour == requested.reminderHour &&
      current.reminderMinute == requested.reminderMinute) {
    sequence = currentSequence;
    activeSlot = currentSlot;
    return true;
  }
  const uint8_t target = currentSlot < 0 ? 0 : static_cast<uint8_t>(1 - currentSlot);
  const uint32_t nextSequence = currentSlot < 0 ? 1 : currentSequence + 1;
  char record[48];
  if (!encodeSettings(requested, nextSequence, record, sizeof(record)) ||
      !storage.writeTemp(record)) return false;
  char verifyTemp[48];
  Settings verified{};
  uint32_t verifySequence = 0;
  if (!storage.readTemp(verifyTemp, sizeof(verifyTemp)) ||
      !decodeSettings(verifyTemp, verified, verifySequence) ||
      verifySequence != nextSequence || verified.reminderHour != requested.reminderHour ||
      verified.reminderMinute != requested.reminderMinute ||
      !storage.replaceTemp(target)) return false;
  char verifySlot[48];
  if (!storage.readSlot(target, verifySlot, sizeof(verifySlot)) ||
      !decodeSettings(verifySlot, verified, verifySequence) ||
      verifySequence != nextSequence || verified.reminderHour != requested.reminderHour ||
      verified.reminderMinute != requested.reminderMinute) return false;
  sequence = nextSequence;
  activeSlot = target;
  return true;
}

}  // namespace reminder::ui
