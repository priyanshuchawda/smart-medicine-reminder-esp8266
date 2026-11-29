# Quick hardware test

1. Build and run native logic tests:
   ` .\scripts\run_tests.ps1 `
2. Compile the ESP8266 firmware:
   ` pio run `
3. Upload to COM4 when the board is connected:
   ` pio run -t upload --upload-port COM4 `
4. Open serial monitor:
   ` pio device monitor --port COM4 --baud 115200 `
5. Run `STATUS`; expect OLED `0x3C` (or `0x3D`) and RTC `0x68`.
6. Run `TEST_BOTH_LEDS`; both external LEDs should light together briefly.
7. For buttons, hold SET to open the menu. CHANGE moves through items; SET selects.
   In an editor, CHANGE changes a value, SET advances, and both buttons together
   go back. Hold both to cancel, or hold SET to save.
8. Choose Test Reminder in the menu to try the alarm without changing the real
   acknowledgement record. SET acknowledges the demo.

Each external LED needs its own 220-330 ohm series resistor. Keep the buzzer
unconnected until its rating is known. Disconnect USB before changing wires.
