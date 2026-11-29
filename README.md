# Smart Medicine Reminder (ESP8266)

Offline daily medicine reminder for a NodeMCU V3 / ESP-12E, DS3231 RTC,
0.96-inch SSD1306 OLED, two push buttons, red LED, and green LED.

## Features

- Configurable daily reminder hour and minute (default 08:00).
- SET short-press acknowledges a due alarm; hold SET for 0.8 seconds to open
  the local settings menu. CHANGE provides the second home information page.
- RTC date/time can be adjusted with the buttons; the RTC retains it on backup
  battery.
- The settings menu contains Set Reminder, Set Clock, Set Date, Test Reminder,
  and Exit. SET and CHANGE gestures are listed in `WIRING.md`.
- Edits remain a draft until saved; Cancel and a 60-second idle timeout discard
  them. Clock updates merge edited fields into a fresh RTC reading.
- Reminder settings use two CRC-checked LittleFS slots, so an interrupted write
  leaves the previous valid schedule intact. Unchanged settings are not written.
- Red D6 LED blinks while due; green D0 and the built-in LED turn on after
  acknowledgement. Each external LED must have its own 220-330 ohm resistor.
- OLED and RTC share the D1/D2 I2C bus. No Wi-Fi or cloud services are used.
- Buzzer is disabled until its electrical requirements are verified.

An acknowledgement records the user's button press, not proof that medicine was
taken. Do not rely on this prototype as the sole reminder for critical medicine.

## Wiring

Follow [WIRING.md](WIRING.md). **The RTC wiring must be moved before using this
firmware:** DS3231 SCL goes to D1 and SDA goes to D2, alongside the OLED. SET
button goes between D5 and GND; CHANGE button goes between D7 and GND. Disconnect
USB before changing connections. The firmware's pin layout is defined in
`include/config.h`.

## Build and upload

```powershell
pio run
.\scripts\run_tests.ps1
pio run -t upload --upload-port COM4
pio device monitor --port COM4 --baud 115200
```

Change COM4 if Windows assigns a different port. If RTC time is invalid after
replacing its battery, set it using the serial command below or the on-device
settings menu.

## Serial commands

| Command | Action |
|---|---|
| `HELP` | List commands |
| `STATUS` | Show RTC, reminder, OLED, storage and demo state |
| `SCAN` | Scan shared I2C bus D1/D2 |
| `SET_TIME YYYY-MM-DD HH:MM:SS` | Set RTC local date/time |
| `SET_REMINDER HH:MM` | Save daily reminder time (24-hour format) |
| `TEST_BOTH_LEDS` | Light red and green together for one second (each needs its own resistor) |
| `ACKNOWLEDGE` | Acknowledge an active demo or due reminder |
| `CLEAR_ACK` | Clear today's saved acknowledgement (for correcting a test press) |
| `DEMO` | Start five-second demo countdown and alarm |
| `RESET_DEMO` | Restart demo countdown |
| `EXIT_DEMO` | Exit demo and return to live reminder |
| `TEST_LED` | Alternate red and green LED outputs briefly |
| `TEST_BOTH_LEDS` | Light red and green at once for one second; each needs its own resistor |

The menu items are Set Reminder, Set Clock, Set Date, Test Reminder, and Exit.
SET selects/advances; CHANGE cycles menu options and adds one to a value. Hold
CHANGE to go to the previous menu item or repeatedly decrease an edited value.
A brief both-button gesture goes back one field (or to the menu); hold both for
one second to discard changes. Hold SET to save and exit. After 60 seconds
without input, unsaved edits are discarded. A due reminder keeps its red LED
alert while the menu is open.

Stable button presses and releases are also reported on serial as
`BUTTON SET ...` and `BUTTON CHANGE ...` for wiring checks.

## Troubleshooting and safety

- `STATUS` should report the OLED at `0x3C`/`0x3D` and DS3231 at `0x68`.
- If the RTC is not detected, verify it shares D1/D2 with the OLED and has 3V3
  and common GND.
- A four-leg tactile button may connect internally by pairs; use the two
  terminals that close only when pressed. Inputs use internal pull-ups and
  connect to GND when pressed.
- Use a separate 220-330 ohm resistor in series with each LED. Red-red-orange-
  gold is 22 kohm, too large for an LED series resistor.
- Check RTC backup-cell charging compatibility. Never charge a non-rechargeable
  CR2032.
- Leave the buzzer disconnected until its voltage/current rating is known.

Native logic tests cover menu transitions, cancel/save/timeout, button
debouncing/chords/repeat, date and time wrap, RTC merge behavior, and CRC slot
failure recovery. Manual hardware steps are in [docs/TESTING.md](docs/TESTING.md).
