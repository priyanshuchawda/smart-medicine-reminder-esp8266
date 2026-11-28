# Resistor-free prototype wiring

Use only the NodeMCU V3 / ESP-12E, DS3231 RTC, and 0.96-inch SSD1306 I2C OLED
for the first hardware test. The built-in NodeMCU LED needs no external wiring
or resistor. The physical acknowledgement switch is optional and disabled by
default; use the serial `ACKNOWLEDGE` command instead.

## Connections

Disconnect USB power while wiring. Use the labels printed on the NodeMCU board.

| NodeMCU | Connect to |
|---|---|
| 3V3 | OLED VDD and DS3231 VCC (confirm module supports 3.3V) |
| GND | OLED GND and DS3231 GND |
| D1 / GPIO5 | OLED SCK/SCL |
| D2 / GPIO4 | OLED SDA |
| D5 / GPIO14 | DS3231 SCL |
| D7 / GPIO13 | DS3231 SDA |
| Built-in LED | No wire; controlled by `LED_BUILTIN` in firmware |
| D7 / GPIO13 | Optional switch signal; disabled by default |
| GND | Other terminal of optional switch |
| D6 / GPIO12 | Reserved buzzer output; leave unconnected for initial build |

This firmware supports the separate I2C pin pairs above by switching the
ESP8266 Wire pins before talking to each module. OLED bus: SDA D2 / SCL D1.
RTC bus: SDA D7 / SCL D5. Do not join these signal lines together. Ensure both
modules and NodeMCU share ground. At 3.3V, I2C pull-ups must not rise above
3.3V. Do not power either I2C module at 5V for this prototype.

### Optional switch, later

The switch is disabled and D7 is used by the RTC SDA line in this wiring. To
add a switch later, choose another unused GPIO in `include/config.h` and adjust
the RTC pin wiring to match. Firmware uses `INPUT_PULLUP`, debounces the
contact, and ignores a switch held during startup until released and pressed
again. For a three-terminal rocker, identify COM and the switched contact from
its markings or with a continuity meter; do not guess the terminal order.

### Buzzer and external LEDs

Leave the unknown buzzer disconnected. `BUZZER_MODE` is `Disabled` in
`include/config.h`; a buzzer may only be enabled after its type, voltage, and
current are confirmed. A GPIO must not directly drive a high-current or
magnetic buzzer; that requires a correctly selected driver.

Leave external red/green LEDs disconnected because there are no series
resistors. Never connect an external LED directly to a GPIO. The onboard LED
provides the initial visual alert and acknowledgement indicator.

### DS3231 battery caution

Inspect the coin cell and RTC board. Some ZS-042 boards charge the backup cell
when powered. A non-rechargeable CR2032 must not be charged. If the board's
charging circuit or battery compatibility is uncertain, remove the coin cell
while powering the RTC for initial tests.

## Expected I2C scan

- `0x68` on the RTC bus (D7/D5): DS3231 RTC
- `0x3C` or `0x3D`: SSD1306 OLED
- `0x57`: possible EEPROM on some RTC boards

The firmware explicitly probes the RTC and both common OLED addresses on their
configured pin pairs.
