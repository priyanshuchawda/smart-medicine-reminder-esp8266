# Current wiring: OLED, RTC, red and green LEDs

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
| D6 / GPIO12 | Red LED anode |
| D0 / GPIO16 | Green LED anode |
| LED cathodes | Join together, then through the single 220 ohm resistor to GND |
| Built-in LED | No external wire; confirmation indicator |

The OLED and RTC use separate I2C pin pairs. Firmware selects the appropriate
pair before communicating with each device. Keep their existing wiring and
power connections unchanged.

## Red and green LEDs with one shared resistor

The user's row placement is:

| Item | Breadboard position |
|---|---|
| D6 jumper wire | A10 |
| D6 jumper | A10 |
| Red LED long leg (anode) | same row as D6 (through a short jumper if needed) |
| D0 jumper | separate row to green LED long leg (anode) |
| Red and green short legs (cathodes) | join in one common row |
| 220 ohm resistor first leg | common-cathode row |
| 220 ohm resistor second leg | GND rail |
| ESP8266 G jumper | GND rail |

Each LED anode connects to its own GPIO output. Join both short legs together,
then connect that common cathode point through the 220 ohm resistor to GND.
Firmware drives only one external LED at a time: D6 red blinks during an alarm;
D0 green lights after acknowledgement. Do not use the LEDs together with this
shared resistor. For independent simultaneous lighting, each LED needs its own
series resistor. Confirm breadboard row connections and LED polarity before
powering.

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
