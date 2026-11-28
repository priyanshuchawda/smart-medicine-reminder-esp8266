# Test and hardware checklist

## Automated logic tests

Run from the repository root in PowerShell:

```powershell
.\scripts\run_tests.ps1
pio run
```

The native tests cover:

- Reminder scheduling before, at, and after 08:00.
- Acknowledgement recovery after restart and reset on a new date.
- Switch debounce and fresh press requirement, including held-at-startup.
- Error state for unavailable persistence and invalid RTC dates.
- Unsigned `millis()` elapsed-time arithmetic across rollover.

## Hardware sequence

1. Disconnect USB. Connect only 3V3 and GND to both modules. Wire OLED SCL/SCK
   to D1 and SDA to D2; wire RTC SCL to D5 and SDA to D7 as shown in `WIRING.md`.
   Leave buzzer, external LEDs, and switch off.
2. Connect USB. On first setup, run `pio run -t uploadfs --upload-port COM4`
   once to initialize LittleFS, then run `pio run -t upload --upload-port COM4`.
   Open serial at 115200. Do not rerun `uploadfs` unless intentionally erasing
   saved acknowledgement history.
3. Send `SCAN`; expect OLED at `0x3C` or `0x3D` on D2/D1, RTC at `0x68` on D7/D5.
4. Send `STATUS` and confirm storage is ready. The display can show RTC error
   until valid time is set.
5. Set local RTC time with `python .\scripts\set_time.py --port COM4`, or send
   a validated `SET_TIME YYYY-MM-DD HH:MM:SS` command manually.
6. Send `TEST_LED`; confirm the built-in LED blinks. This does not alter alarm
   state or acknowledgement history.
7. To test the actual alarm without waiting until 08:00, set the RTC to a time
   after 08:00 on the current date. The daily alert should start. Send
   `ACKNOWLEDGE`; the LED should become steady and the OLED should show
   “Medicine Taken” with a drawn check mark.
8. Send `STATUS`, reset the board, then confirm the acknowledgement remains for
   that date. Advance the RTC to the next date and confirm the daily state
   resets. Restore the correct time afterward.
9. `TEST_ALARM` starts an isolated demo; `STOP_TEST` ends it without writing
   acknowledgement history.
10. Keep the buzzer disconnected until its electrical ratings are known.

## Fault checks

- Missing RTC: firmware reports ERROR and refuses to trigger from invalid time.
- Lost RTC backup power: firmware reports ERROR; set time explicitly with
  `SET_TIME`. Startup never overwrites RTC time automatically.
- Missing OLED: serial commands and diagnostics remain available; check the
  address and wiring.
- LittleFS mount/write/read failure: firmware reports ERROR. A failed
  acknowledgement write does not mark the reminder taken.
- Invalid date/time: `SET_TIME` rejects dates outside 2000-2099, impossible
  calendar days, or invalid clock fields.

Do not upload or energize the buzzer until you are ready to perform the wiring
sequence and have identified its electrical requirements.
