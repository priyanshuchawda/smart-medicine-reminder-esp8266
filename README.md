# Smart Medicine Reminder (ESP8266)

Offline daily reminder for a NodeMCU V3 / ESP-12E with a DS3231 RTC and a
0.96-inch SSD1306 I2C OLED. The OLED uses D1/D2 and the RTC uses D5/D7;
firmware switches the ESP8266 I2C pins between the devices. The first
prototype needs no external LEDs,
resistors, switch, buzzer, Wi-Fi, phone, or server. It uses the NodeMCU's
built-in LED. A due reminder can be acknowledged with the USB serial command
`ACKNOWLEDGE`; optional rocker switch support is available in `include/config.h`.

This records an acknowledgement, not proof that medicine was taken. Do not rely
on it as the sole reminder for critical medication.

## Behavior

- The RTC runs the daily reminder at 08:00 local RTC time.
- A pending reminder activates after 08:00, including after an ESP restart.
- The built-in LED blinks during an alarm, turns off while waiting, and stays
  steadily lit after acknowledgement until the calendar date changes.
- The OLED shows time and WAITING, ALARM, ACKNOWLEDGED, or ERROR status. The
  acknowledgement check mark is drawn with graphics.
- Acknowledgement is stored in LittleFS by date. The alarm remains active and
  an error is reported if the date cannot be saved.
- The buzzer mode is disabled by default. Do not enable/connect the buzzer until
  its voltage, current, and type are verified.
- Wi-Fi is not initialized or used.

## Wiring and safety

Follow [WIRING.md](WIRING.md). For initial testing, connect only USB, OLED, and
RTC; leave D6 and all buzzer/external LED connections unused. No switch is
needed for serial acknowledgement. Disconnect USB before changing wiring.

Set the RTC explicitly using `SET_TIME` or `scripts/set_time.py`. Firmware does
not silently set time during startup. If the RTC reports lost power, the
reminder stays in ERROR until time is set.

Check the coin cell on the DS3231 board. Some ZS-042-style boards charge the
battery while powered; do not use a non-rechargeable CR2032 in a charging
circuit. Remove the coin cell while testing if the board's charging circuit or
battery type is uncertain.

## Build, test, upload

In PowerShell from the project folder:

```powershell
pio run
.\scripts\run_tests.ps1
python -m pip install pyserial
# First installation only: initialize the acknowledgement filesystem
pio run -t uploadfs --upload-port COM4
pio run -t upload --upload-port COM4
pio device monitor --port COM4 --baud 115200
```

Upload is not needed to compile or run native tests. The project targets
`nodemcuv2` (NodeMCU 1.0 / ESP-12E). Change the port if Windows assigns a
different COM number. Set the clock and time zone correctly in Windows before
using the Python time synchronization script.

The first `uploadfs` erases/recreates the LittleFS partition, so run it only on
initial setup or when intentionally resetting saved acknowledgement data. A
normal firmware upload preserves acknowledgement history.

## Serial commands

Open the monitor at 115200 baud and send newline-terminated commands:

| Command | Action |
|---|---|
| `HELP` | List commands |
| `STATUS` | Print RTC, display, storage, reminder and acknowledgement state |
| `SCAN` | Scan both configured I2C pin pairs (OLED `0x3C`/`0x3D`, RTC `0x68`) |
| `SET_TIME YYYY-MM-DD HH:MM:SS` | Validate and explicitly set RTC local time |
| `ACKNOWLEDGE` | Save acknowledgement if an actual reminder is due |
| `TEST_LED` | Blink the built-in LED without changing reminder state |
| `TEST_ALARM` | Run a visual demo alarm without changing acknowledgement history |
| `STOP_TEST` | Stop the demo alarm |
| `TEST_BUZZER` | Test only if buzzer mode has been enabled after electrical verification |

For example: `SET_TIME 2026-11-28 19:30:00`. Alternatively, close the serial
monitor and run `python .\scripts\set_time.py --port COM4`; only one program can
own COM4 at a time.

## Tests and troubleshooting

Native state-logic tests cover scheduling, date rollover/restart recovery,
switch debounce and startup-held behavior, storage error state, invalid RTC
dates, and `millis()` rollover. See [docs/TESTING.md](docs/TESTING.md) for the
hardware test sequence and fault checks.

If the OLED is missing, run `SCAN`; the firmware probes both common OLED
addresses before initialization. If the RTC is missing, check SDA/SCL, power,
ground, and the `0x68` address. If the OLED is the only connected I2C device,
the screen can still report an RTC error while serial diagnostics remain
available.
