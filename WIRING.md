# Two-button wiring (new firmware)

Disconnect USB before moving wires. The new firmware puts the OLED and DS3231
on one shared I2C bus and uses the former RTC pins for two buttons. Do not run
this wiring with the old firmware, or the RTC will not be found.

| NodeMCU pin | Connect to |
|---|---|
| 3V3 | OLED VDD and DS3231 VCC |
| GND | OLED GND, DS3231 GND, both button return contacts, LED resistor returns |
| D1 / GPIO5 | OLED SCK/SCL and DS3231 SCL |
| D2 / GPIO4 | OLED SDA and DS3231 SDA |
| D5 / GPIO14 | SET / OK button, other button contact to GND |
| D7 / GPIO13 | CHANGE / + button, other button contact to GND |
| D6 / GPIO12 | Red alarm LED anode through its own 220-330 ohm resistor |
| D0 / GPIO16 | Green confirmation LED anode through its own 220-330 ohm resistor |
| LED cathodes | Each LED short leg to GND (each has its own series resistor) |

Both buttons use `INPUT_PULLUP`; pressing connects the input to GND. For a
four-leg tactile button, use legs on opposite sides of the internal contact
pair. Verify with continuity mode if unsure. Do not connect a button to 3V3.

Each LED gets its own resistor in series: GPIO -> resistor -> LED long leg;
LED short leg -> GND. Do not share one resistor between the LEDs. Use only
220-330 ohm parts; the earlier red-red-orange-gold resistor is 22 kohm and is
not suitable for an LED series resistor.

## Buttons

- **Home:** short SET acknowledges a due reminder; hold SET 0.8 seconds to open
  settings. Short CHANGE shows the information page; hold CHANGE returns home.
- **Menu:** short SET selects; short CHANGE moves down; hold CHANGE moves up;
  hold SET saves and exits. Hold both buttons for one second to cancel.
- **Edit:** short SET advances to the next field; short CHANGE adds one. Hold
  CHANGE to decrease repeatedly, accelerating while held. A brief both-button
  gesture goes back one field or to the menu; hold both for one second to
  discard all edits. Hold SET to save and exit.
- Menu entries are Set Reminder, Set Clock, Set Date, Test Reminder, and Exit.
- A 60-second idle timeout discards unsaved edits. The due red LED keeps
  blinking while the menu is open; press both briefly to get back to the menu
  and then home before acknowledging with SET.
- Reminder time is stored in two CRC-checked LittleFS slots. Clock date/time is
  stored by the DS3231. Editing only the reminder never writes the RTC clock.
- Serial `SET_TIME YYYY-MM-DD HH:MM:SS` and `SET_REMINDER HH:MM` remain
  available for setup and diagnostics.
- Stable button gestures print on serial during hardware checks. `TEST_BOTH_LEDS`
  lights both external LEDs for one second; each needs its own series resistor.

## Existing modules and safety

The OLED and DS3231 share D1/D2 because their I2C addresses differ (OLED
`0x3C` or `0x3D`; RTC `0x68`). Keep both powered from 3V3 and common GND.
Some ZS-042 RTC boards charge their backup cell. Never charge a non-rechargeable
CR2032; remove the battery while testing if module compatibility is uncertain.

The buzzer stays disconnected and disabled until its voltage/current and type
are confirmed. The built-in NodeMCU LED remains available as a secondary
acknowledgement indicator.

## Before applying power

1. Disconnect USB.
2. Move RTC SCL from D5 to D1 and RTC SDA from D7 to D2. Keep the OLED on D1/D2.
3. Wire SET between D5 and GND; wire CHANGE between D7 and GND.
4. Confirm each external LED has its own 220-330 ohm resistor in series.
5. Reconnect USB and use `STATUS`; expect OLED `0x3C`/`0x3D` and RTC `0x68`.
