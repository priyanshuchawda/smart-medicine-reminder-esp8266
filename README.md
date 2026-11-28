# Smart Medicine Reminder (ESP8266)

Standalone daily medicine reminder built for a NodeMCU V3 / ESP-12E. It uses a
DS3231 real-time clock, a 0.96-inch SSD1306 I2C OLED, red and green LEDs, a
buzzer, and a physical acknowledgement switch. It does not require Wi-Fi, an
app, or a server.

## Behavior

- Reminder time: 08:00 according to the DS3231.
- When due, the red LED blinks and buzzer beeps until the switch is pressed.
- Acknowledgement is saved by date in LittleFS, so an ESP restart does not
  repeat an acknowledged reminder that day.
- The green LED indicates acknowledgement until the RTC date rolls over.
- OLED displays time, reminder status, and acknowledgement state.

This records an acknowledgement, not proof that medicine was taken. Do not use
it as the only reminder for critical medication.

## Hardware and safety

See [WIRING.md](WIRING.md) for the pin map. Two 220-330 ohm resistors are needed
for the external LEDs. Verify the buzzer voltage and current before connecting;
use a driver transistor if needed. Keep I2C pull-ups at 3.3V or lower for the
ESP8266. The JHD162A parallel LCD is not part of the OLED wiring profile.

## Build and upload on Windows

Install PlatformIO Core and connect the NodeMCU. From this folder, run:

```powershell
pio run
pio run -t upload
pio device monitor
```

The project targets `nodemcuv2` (NodeMCU 1.0 / ESP-12E), uses COM4 for upload,
and opens the serial monitor at 115200 baud. Change `upload_port` in
`platformio.ini` if Windows assigns a different COM port.

If the DS3231 reports that it lost power, firmware initializes it from the
computer's local time captured during compilation. Check the Windows clock and
timezone before the first upload. The firmware uses the RTC's stored time as-is
and does not apply a timezone conversion.

