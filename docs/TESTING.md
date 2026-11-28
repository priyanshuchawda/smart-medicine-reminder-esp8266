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

## Red LED wiring and firmware upload

1. Disconnect USB before wiring.
2. Preserve OLED and RTC connections: OLED SCK/SCL to D1, OLED SDA to D2; RTC
   SCL to D5, RTC SDA to D7. Keep both modules' VCC/GND as they are.
3. Add the red LED in series with the 220 ohm resistor on D6 as described in
   `WIRING.md`. Keep the buzzer disconnected.
4. Reconnect USB and upload: `pio run -t upload --upload-port COM4`.
5. Open `pio device monitor --port COM4 --baud 115200`.
6. Send `STATUS`; expected devices are OLED at `0x3C` or `0x3D`, RTC at `0x68`.
7. Send `DEMO`. OLED displays Medicine / Time: 8:00 AM for five seconds, then
   D6 blinks and the display asks for serial acknowledgement.
8. Send `ACKNOWLEDGE`. D6 turns off, the built-in LED lights, and OLED displays
   Medicine / Taken with a drawn check mark. Demo acknowledgement does not
   update the RTC or saved real reminder date.
9. Send `RESET_DEMO` to repeat the sequence. Send `EXIT_DEMO` to return to the
   live reminder without changing its history.
10. Test the actual daily alarm separately: after 08:00 RTC time, D6 blinks.
    Send `ACKNOWLEDGE` to save today's real acknowledgement. Resetting the
    board should preserve it until the RTC date changes.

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
