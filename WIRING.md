# Current wiring: OLED, RTC, red LED

Preserve the working connections already in place. Disconnect USB power before
adding the red LED.

| NodeMCU pin | Connect to |
|---|---|
| 3V3 | OLED VDD and DS3231 VCC |
| GND | OLED GND, DS3231 GND, and LED cathode return |
| D1 / GPIO5 | OLED SCK/SCL |
| D2 / GPIO4 | OLED SDA |
| D5 / GPIO14 | DS3231 SCL |
| D7 / GPIO13 | DS3231 SDA |
| D6 / GPIO12 | Red LED anode through 220 ohm resistor |
| Built-in LED | No external wire; confirmation indicator |

The OLED and RTC use separate I2C pin pairs. Firmware selects the appropriate
pair before communicating with each device. Keep their existing wiring and
power connections unchanged.

## Red LED on breadboard

The user's row placement is:

| Item | Breadboard position |
|---|---|
| D6 jumper wire | A10 |
| 220 ohm resistor first leg | B10 |
| 220 ohm resistor second leg | B15 |
| Red LED long leg (anode) | C15 |
| Red LED short leg (cathode) | C20 |
| ESP8266 G jumper | A20 |

On a standard breadboard, A-E holes in the same numbered row are connected:
D6 at A10 connects to the resistor at B10, and the resistor at B15 connects
to the LED anode at C15. The short LED leg returns to GND at row 20. Confirm
your breadboard's row layout before powering it. The 220 ohm resistor must be
in series with the LED.

## Buzzer and switch

The buzzer stays disconnected. It has no GPIO assignment until its voltage,
current, and active/passive type are verified and another suitable GPIO is
chosen. Do not reconnect it to D6; D6 is now the red LED output.

No physical acknowledgement switch is used. Send `ACKNOWLEDGE` over the serial
monitor when the demo alarm is active or when a real reminder is due.

## RTC battery and voltage safety

Keep the OLED and RTC powered from the same 3.3V/GND rails as currently wired.
I2C signals must remain at or below 3.3V. Check the coin cell and RTC module:
some ZS-042 boards charge the backup cell while powered. Never charge a
non-rechargeable CR2032; remove the battery while testing if compatibility is
uncertain.

Expected addresses: OLED `0x3C` or `0x3D` on D2/D1; DS3231 `0x68` on D7/D5.
