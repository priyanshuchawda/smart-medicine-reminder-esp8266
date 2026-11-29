# Build, hardware testing and acceptance

## Reported bench status

On 29 November 2026 the builder reported the OLED at 0x3C, DS3231 at 0x68 with valid local time, SET and CHANGE button responses, and completed assembly with two separate 220 Ω LED resistors. COM4 was used to upload firmware. This is a record of reported observations; the remaining checklist is a test procedure, not a claim that every test has passed.

## 1. Build and native tests

From the repository root on Windows:

```powershell
.\scripts\run_tests.ps1
pio run
```

The native script uses g++ in C++17 mode with warnings treated as errors. Existing logic tests cover daily reminder states, date validation, rollover, demo isolation, settings navigation, button gestures, RTC field merge and CRC-slot recovery. Record the command results and tested commit before making a release.

## 2. Hardware bring-up

Verify [the wiring guide](../WIRING.md) with USB disconnected. In particular, check that **each LED has its own 220 Ω resistor** and that both switches connect to GND only when pressed. Leave the buzzer disconnected.

```powershell
pio device list
pio run -t upload --upload-port COM4
pio device monitor --port COM4 --baud 115200
```

Send newline-terminated commands. Use the actual port if different from COM4.

| Test | Expected result |
|---|---|
| SCAN | OLED 0x3C or 0x3D; DS3231 0x68 |
| STATUS | Valid RTC time, display present, storage ready, correct reminder |
| TEST_LED | LED output test |
| TEST_BOTH_LEDS | Both external LEDs illuminate together briefly, then restore normal behavior |
| Button SET | Serial gesture log and expected UI response |
| Button CHANGE | Serial gesture log and expected UI response |

If the RTC time is invalid, set it from the device settings or use SET_TIME YYYY-MM-DD HH:MM:SS. Compare with a trusted local clock; do not change a valid RTC unnecessarily.

## 3. Safe demonstration

1. Hold SET to open settings. Select Test Reminder using CHANGE and SET.
2. Observe the five-second countdown and the red LED blinking when the demo becomes due.
3. Short-press SET. Red goes off, green comes on and the OLED shows the taken confirmation.
4. After the confirmation, the demo returns to normal UI operation. Verify STATUS shows no change to real acknowledgement history.

Serial equivalents: DEMO, ACKNOWLEDGE, EXIT_DEMO. RESET_DEMO repeats the countdown. If a real reminder is due, distinguish the live alarm from the demonstration.

## 4. Navigation and reliability checklist

Record pass/fail and observations for each test.

- [ ] SET hold opens menu; CHANGE cycles items; hold CHANGE moves backwards.
- [ ] Set Reminder edits hour/minute; save and verify the configured time with STATUS.
- [ ] Cancel with both buttons held; verify the active schedule was not changed.
- [ ] Brief both-button gesture goes back in the editor.
- [ ] Holding CHANGE decreases and repeats; values wrap correctly.
- [ ] Leave an unsaved edit idle for 60 seconds; verify it is discarded.
- [ ] Change only the reminder and verify the RTC keeps advancing without resetting.
- [ ] Check valid clock/date edits, including month lengths and leap years.
- [ ] Verify a due real alarm continues blinking while settings are open.
- [ ] Verify a real acknowledgement switches red off and green on.
- [ ] Restart after acknowledgement; verify it is retained for the same day.
- [ ] Restart before acknowledgement after the due time; verify the alarm resumes.
- [ ] Verify calendar rollover resets the daily acknowledgement.
- [ ] Disconnect USB and verify RTC backup timekeeping only with a compatible installed battery.
- [ ] Restore the intended reminder and RTC time after testing.

Use the isolated demo for routine demonstrations. Real scheduling/rollover tests should be performed with a clearly identified test schedule or bench date; restore actual time afterward and avoid altering real medication history. CLEAR_ACK is a diagnostic correction command, not a normal operating control.

## 5. Known boundaries

This is a visual, USB-powered educational reminder. It cannot alert while USB power is absent, even if RTC backup timekeeping works. There is no audible alarm in this configuration and no sensor confirming that medicine was swallowed. Do not use it as the sole reminder for critical medication.
