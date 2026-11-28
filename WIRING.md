# Wiring guide

Target: NodeMCU V3 / ESP-12E (ESP8266), DS3231 RTC, and 0.96-inch SSD1306
128x64 I2C OLED. The OLED and RTC share the I2C bus.

## Connections

| Component | Pin | NodeMCU / connection |
|---|---|---|
| DS3231 | VCC | 3V3 (check the RTC module supports 3.3V) |
| DS3231 | GND | GND |
| DS3231 | SDA | D2 / GPIO4 |
| DS3231 | SCL | D1 / GPIO5 |
| OLED | VDD | 3V3 |
| OLED | GND | GND |
| OLED | SDA | D2 / GPIO4, shared with RTC SDA |
| OLED | SCK/SCL | D1 / GPIO5, shared with RTC SCL |
| Red LED | Anode (long leg) | D5 / GPIO14 through 220-330 ohm resistor |
| Red LED | Cathode (short leg) | GND |
| Green LED | Anode (long leg) | D0 / GPIO16 through 220-330 ohm resistor |
| Green LED | Cathode (short leg) | GND |
| Buzzer | Signal | D6 / GPIO12, use a transistor driver if its current requires one |
| Buzzer | Ground | GND |
| Acknowledge switch | One terminal | D7 / GPIO13 |
| Acknowledge switch | Other terminal | GND |

Keep I2C signals at or below 3.3V. Power the OLED from 3.3V as the initial
choice. Check the RTC module's I2C pull-ups too; do not let them pull SDA/SCL
to 5V. All modules need a common ground. Never connect an external LED directly
to an ESP8266 GPIO; use a series resistor. Check buzzer voltage/current before
connecting it.

The JHD162A LCD is not used in this configuration. It can be used later with an
I2C backpack or a redesigned pin map.

## Firmware behavior

- The DS3231 supplies time; the reminder activates daily at 08:00 RTC time.
- At/after 08:00, the red LED blinks and the buzzer beeps until the switch is
  pressed. A switch press before the alarm is due is ignored.
- OLED shows the current time, next dose, active alert, or acknowledgement.
- Acknowledgement date is stored in ESP8266 LittleFS and survives restarts.
- Green LED stays on after acknowledgement until the RTC date changes.
- If the RTC reports lost power, it is set to the computer's local time from
  the firmware compile timestamp. Check Windows date, time, and timezone before
  first upload.

OLED address defaults to `0x3C` (set in `src/main.cpp`). Some modules use `0x3D`.

## CLI commands

```powershell
pio run
pio run -t upload
pio device monitor
```

The serial monitor uses 115200 baud. Upload and monitor ports are set to COM4
in `platformio.ini`; update them if Windows assigns a different COM port.
