# Tests and final hardware demonstration

## Automated checks

Run from the project root in PowerShell:

```powershell
.\scripts\run_tests.ps1
pio run
```

Native logic tests cover 08:00 scheduling, acknowledgement/date rollover,
restart recovery, storage and RTC error states, invalid dates, timer rollover,
and the demo's five-second countdown, acknowledgement, and reset behavior.

## Two-button wiring and firmware upload

1. Disconnect USB before wiring.
2. Wire OLED and RTC together on D1/SCL and D2/SDA. Keep both modules' VCC/GND
   as they are.
3. Connect SET between D5 and GND and CHANGE between D7 and GND.
4. Use separate series resistors for the D6 red and D0 green LEDs as described
   in `WIRING.md`. Keep the buzzer disconnected.
5. Reconnect USB and upload: `pio run -t upload --upload-port COM4`.
6. Open `pio device monitor --port COM4 --baud 115200` and send `STATUS`;
   expected devices are OLED at `0x3C` or `0x3D`, RTC at `0x68`.
7. Send `DEMO`; after the five-second countdown, D6 blinks. Send
   `ACKNOWLEDGE`; D6 turns off and the OLED shows Medicine / Taken.
8. For physical control, short SET acknowledges a due reminder. Hold SET for
   0.8 seconds to enter settings. CHANGE increments a value; SET advances.
   Hold SET in settings to save and exit.
9. Settings cover reminder hour/minute and RTC year/month/day/hour/minute.
   Cycle the RTC date/time values carefully, then confirm the OLED and STATUS.

If a real alarm is already due, DEMO temporarily takes control of the LEDs.
`EXIT_DEMO` returns control to the real reminder, which resumes if still due.

## Fault checks

- Missing RTC or lost backup power: firmware shows an RTC/time error; set time
  explicitly with `SET_TIME YYYY-MM-DD HH:MM:SS`.
- Missing OLED: serial diagnostics continue; run `SCAN` and inspect D1/D2.
- LittleFS error: real acknowledgement is not recorded and the alarm remains
  active. Demo acknowledgement remains separate from LittleFS history.
- No sound is expected: buzzer support is disabled and it must remain
  disconnected until electrically identified.
