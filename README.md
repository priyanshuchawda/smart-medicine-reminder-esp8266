# Smart Medicine Reminder — ESP8266

A standalone, offline daily medicine-reminder prototype built with a NodeMCU V3 (ESP8266 / ESP-12E), a DS3231 real-time clock, a 128 × 64 OLED, two tactile buttons and red/green status LEDs. The user can set the reminder, clock and date directly on the device without a phone, computer or internet connection during normal operation.

## What it does

| State | Red LED (D6) | Green LED (D0) | OLED |
|---|---|---|---|
| Waiting | Off | Off | Current time, date and reminder time |
| Reminder due | Blinking | Off | Due status and acknowledgement instruction |
| Acknowledged | Off | On | Taken today |
| Next calendar day | Off until due | Off | New daily reminder |

The default reminder is **08:00 local RTC time**, adjustable using the buttons. A pending reminder is also detected after a restart later that day. The acknowledgement date is stored in LittleFS; restarting does not normally repeat an acknowledged reminder for the same date. The onboard LED is a secondary confirmation indicator.

**Scope:** this is a visual reminder; the buzzer is intentionally disabled and disconnected. An acknowledgement records a button press, not proof of medicine consumption. Do not rely on this educational prototype as the only reminder for critical medication.

## Hardware

| Part | Quantity | Details |
|---|---:|---|
| NodeMCU V3 / ESP-12E | 1 | ESP8266, USB power/programming |
| SSD1306 I²C OLED | 1 | 128 × 64, detected at 0x3C |
| DS3231 RTC module | 1 | I²C address 0x68 |
| Red LED | 1 | Reminder indicator |
| Green LED | 1 | Confirmation indicator |
| Resistor | 2 | **220 Ω each**, one per LED |
| Normally-open tactile push button | 2 | SET and CHANGE |
| Breadboard and jumper wires | As needed | Common ground, shared I²C |
| USB cable | 1 | Power and serial diagnostics |

### Pin map

| NodeMCU | GPIO | Function |
|---|---:|---|
| D0 | 16 | Green LED through 220 Ω |
| D1 | 5 | OLED SCK + RTC SCL |
| D2 | 4 | OLED SDA + RTC SDA |
| D5 | 14 | SET button to ground |
| D6 | 12 | Red LED through 220 Ω |
| D7 | 13 | CHANGE button to ground |
| 3V / 3V3 | — | OLED VDD and RTC VCC |
| G / GND | — | Common ground |

See [WIRING.md](WIRING.md) for the complete circuit, breadboard coordinates, resistor colour codes and electrical precautions. The pin map is defined in [include/config.h](include/config.h).

## Using the device

Hold SET for about 0.8 seconds to open the settings menu. Use CHANGE to move through the options and SET to select.

| Screen | Short SET | Hold SET (~0.8 s) | Short CHANGE | Hold CHANGE (~0.8 s) |
|---|---|---|---|---|
| Home | Acknowledge a due reminder | Open menu | Toggle information page | Return to main page |
| Menu | Select item | Save and exit | Next item | Previous item |
| Edit | Next field | Save and exit | Increase value | Decrease, with repeat |

In an editor, briefly press both buttons together to go back one field (or return to the menu). Hold both for one second in settings to cancel and discard unsaved edits. After 60 seconds without input, unsaved edits are discarded. Exit in the menu saves and returns home.

Menu entries:

- **Set Reminder:** hour and minute, in 24-hour format.
- **Set Clock:** current RTC hour and minute.
- **Set Date:** RTC year, month and day.
- **Test Reminder:** five-second demonstration countdown, followed by a blinking red LED. Press SET to acknowledge the demo; the real acknowledgement history is unchanged.
- **Exit:** save and return home.

A due real reminder retains its red LED alert while settings are open. If a real alarm is due while editing, a short SET press cancels the editing session and returns home; a subsequent short SET press acknowledges the reminder. Use Test Reminder when demonstrating rather than acknowledging a real reminder accidentally.

## Firmware design

- Arduino C++ via PlatformIO, target `nodemcuv2`.
- OLED and RTC share a 3.3 V I²C bus, with distinct addresses.
- Non-blocking reminder, LED and button logic; debounced press/hold/chord handling.
- Draft settings are separate from the active schedule. Cancelling or timing out discards drafts.
- Clock edits merge changed fields into a fresh RTC reading. Changing only the reminder does not rewrite the RTC.
- Reminder configuration uses two CRC-checked LittleFS slots for interrupted-write recovery; unchanged settings are not rewritten.
- Daily acknowledgement is stored separately from configuration and demo state.

| Path | Purpose |
|---|---|
| [src/main.cpp](src/main.cpp) | Hardware I/O, display, serial commands and application loop |
| [include/config.h](include/config.h) | GPIO assignments and default schedule |
| [include/reminder.h](include/reminder.h) | Reminder/date logic |
| [include/ui_logic.h](include/ui_logic.h) | Navigation, button events and configuration logic |
| [test/test_reminder](test/test_reminder) | Native C++ regression tests |
| [scripts](scripts) | Test runner and RTC synchronization utility |
| [docs/TESTING.md](docs/TESTING.md) | Build, hardware verification and demonstration checklist |

## Build and upload (Windows)

Install PlatformIO Core and a C++17 compiler (g++ for the native test script). From the repository root:

```powershell
pio run
.\scripts\run_tests.ps1
pio device list
pio run -t upload --upload-port COM4
pio device monitor --port COM4 --baud 115200
```

Use the actual serial port if Windows assigns another one. Close the monitor before uploading. For initial clock setup, verify Windows local time and use the on-device menu or the serial command below. The RTC is not automatically rewritten to build time on every restart.

## Serial reference (115200 baud, newline-terminated commands)

| Command | Action |
|---|---|
| `HELP` | List commands |
| `STATUS` | Show device, RTC, storage, reminder and demo state |
| `SCAN` | Scan shared I²C bus |
| `SET_TIME YYYY-MM-DD HH:MM:SS` | Set local RTC date and time |
| `SET_REMINDER HH:MM` | Save daily reminder time |
| `ACKNOWLEDGE` | Acknowledge an active demo or due real reminder |
| `CLEAR_ACK` | Clear today's acknowledgement (diagnostics/correction only) |
| `DEMO` | Start an isolated demo countdown |
| `RESET_DEMO` | Restart demo countdown |
| `EXIT_DEMO` | Restore live reminder |
| `TEST_LED` | Exercise LED outputs |
| `TEST_BOTH_LEDS` | Light both external LEDs together for one second |

## Assembly and verification status

As reported on 29 November 2026, the OLED was detected at 0x3C, the RTC at 0x68 with valid local time, both push buttons responded, and assembly was completed with two separate 220 Ω resistors. These are reported bench observations, not an independent certification. Use the [test checklist](docs/TESTING.md) to record final functional and power-cycle results.

The concept was inspired by a smart medicine reminder Instagram reel by @mechatronics_master8; this implementation uses ESP8266, a smaller OLED and actual push buttons instead of the depicted Arduino/LCD/buzzer arrangement.
