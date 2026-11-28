# Smart Medicine Reminder (ESP8266)

Offline daily reminder for a NodeMCU V3 / ESP-12E, DS3231 RTC, and 0.96-inch
SSD1306 OLED. The existing OLED wiring (D1/D2) and RTC wiring (D5/D7) are
preserved. The ESP8266 switches its I2C pin selection between the two modules.

The alarm uses a red external LED on D6 through a 220 ohm resistor. The
NodeMCU's built-in LED lights steadily after acknowledgement. The rocker switch
is not used; serial `ACKNOWLEDGE` is the confirmation control. The buzzer has no
GPIO assignment and remains disconnected pending electrical identification.

## Reminder and demo behavior

- Real reminder is scheduled daily at 08:00 local RTC time.
- A pending reminder activates after 08:00, including after an ESP restart.
- Red D6 LED blinks during a real or demo alarm. The buzzer is disabled.
- A real reminder acknowledgement is stored in LittleFS by date. A failed save
  leaves the alarm active and reports an error.
- A real acknowledgement lights the built-in LED until the RTC date changes.
- `DEMO` displays Medicine / Time: 8:00 AM for five seconds, then blinks D6.
  `ACKNOWLEDGE` stops the demo, turns off D6, lights the built-in LED, and shows
  Medicine / Taken with a graphics-drawn check mark. Demo actions do not change
  RTC time or real acknowledgement history.
- `RESET_DEMO` restarts the five-second demo countdown.
- `EXIT_DEMO` exits the demo immediately and restores any pending real alarm.
- Wi-Fi is not initialized or used.

This records an acknowledgement, not proof that medicine was taken. Do not rely
on it as the sole reminder for critical medication.

## Wiring and safety

Follow [WIRING.md](WIRING.md). Disconnect USB before changing wires. Keep the
buzzer and all other external LEDs disconnected. Check the DS3231 coin-cell
type and charging circuit; a non-rechargeable CR2032 must not be charged.

## Build, test, upload

```powershell
pio run
.\scripts\run_tests.ps1
pio run -t upload --upload-port COM4
pio device monitor --port COM4 --baud 115200
```

The project targets `nodemcuv2` (NodeMCU 1.0 / ESP-12E). Change the port if
Windows assigns a different COM number. RTC time is set explicitly with
`SET_TIME YYYY-MM-DD HH:MM:SS`; firmware never replaces valid RTC time at boot.

## Serial commands

Open the monitor at 115200 baud and send newline-terminated commands:

| Command | Action |
|---|---|
| `HELP` | List commands |
| `STATUS` | Print RTC, display, storage, real reminder, and demo state |
| `SCAN` | Scan OLED D2/D1 and RTC D7/D5 I2C pin pairs |
| `SET_TIME YYYY-MM-DD HH:MM:SS` | Validate and set RTC local time |
| `DEMO` | Show the demo screen, wait five seconds, then blink red LED |
| `ACKNOWLEDGE` | Acknowledge the active demo or a due real reminder |
| `RESET_DEMO` | Restart the demo countdown without changing real reminder history |
| `EXIT_DEMO` | Exit demo and restore the live reminder |
| `TEST_LED` | Blink built-in LED without changing reminder state |

For example: `SET_TIME 2026-11-28 19:30:00`.

## Tests and troubleshooting

Native logic tests cover daily scheduling, date rollover and restart recovery,
storage and RTC errors, invalid dates, `millis()` rollover, and the demo
countdown/acknowledgement/reset flow. See [docs/TESTING.md](docs/TESTING.md) for
the hardware test sequence.

If an I2C module is missing, run `SCAN` and check its assigned pin pair. OLED
addresses are usually `0x3C` or `0x3D`; the DS3231 is `0x68`.
