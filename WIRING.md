# Hardware assembly and wiring

This is the final two-button breadboard configuration. It replaces the earlier separate I²C buses and single shared LED resistor. Both installed LED resistors are **220 Ω**.

Disconnect USB before moving any wires. Use the printed NodeMCU pin labels, not the physical position in a generic board photo.

## 1. Electrical connections

| Component pin | NodeMCU connection |
|---|---|
| OLED GND | G / common ground |
| OLED VDD | 3V (3.3 V) |
| OLED SCK | D1 (GPIO5) |
| OLED SDA | D2 (GPIO4) |
| RTC GND | G / common ground |
| RTC VCC | 3V (3.3 V) |
| RTC SCL | D1 (GPIO5) |
| RTC SDA | D2 (GPIO4) |
| RTC SQW, 32K | Not connected |
| SET button contact 1 | D5 (GPIO14) |
| SET button contact 2 | G |
| CHANGE button contact 1 | D7 (GPIO13) |
| CHANGE button contact 2 | G |
| Red LED anode (long leg) | D6 (GPIO12) through its own 220 Ω resistor |
| Red LED cathode (short leg) | G |
| Green LED anode (long leg) | D0 (GPIO16) through its own 220 Ω resistor |
| Green LED cathode (short leg) | G |

Leave external connections to D3, D4, D8, RX and TX unused. The onboard status LED requires no external wiring. The buzzer is not installed or assigned a GPIO.

```text
D1 -----+----- OLED SCK
        +----- RTC SCL
D2 -----+----- OLED SDA
        +----- RTC SDA
3V -----+----- OLED VDD
        +----- RTC VCC

D5 ----- [SET, normally open] -------- GND
D7 ----- [CHANGE, normally open] ----- GND
D6 ----- [220 ohm] ----- red LED ---- GND
D0 ----- [220 ohm] ----- green LED -- GND

OLED GND, RTC GND and all returns ------ ESP G
```

Both I²C modules share the same clock and data lines. Expected addresses: OLED 0x3C (some modules use 0x3D) and RTC 0x68. An additional RTC EEPROM address may be present depending on the module.

## 2. Breadboard placement

The following layout documents the assembly instructions used for this build. The button footprints were reported by the builder; the other coordinates are a reproducible reference layout, not independently inspected physical measurements. Alternative holes are fine if electrically equivalent.

On a standard solderless breadboard, A–E in one numbered row are connected; F–J form a separate group. The centre gap separates the two groups. A power rail may be split; verify continuity and bridge segments only if needed.

### Shared OLED/RTC connections

| Row | Column A: ESP wire | Column B: OLED wire | Column C: RTC wire |
|---:|---|---|---|
| 1 | G | GND | GND |
| 2 | 3V | VDD | VCC |
| 3 | D1 | SCK | SCL |
| 4 | D2 | SDA | SDA |

Connect breadboard hole D1 (column D, row 1) to the negative rail. It is a ground junction, **not** NodeMCU signal D1. Use male-to-female jumpers for module headers and the breadboard as appropriate.

### Push buttons

| | SET | CHANGE |
|---|---|---|
| Button legs | E5, E6, F5, F6 | E10, E11, F10, F11 |
| ESP signal jumper | ESP D5 → breadboard D5 | ESP D7 → breadboard D10 |
| Return jumper | G6 → negative rail | G11 → negative rail |

The buttons straddle the centre gap. Four-leg tactile switches have two internally connected pairs. Verify the selected contacts are open when released and closed when pressed. Both buttons use internal pull-ups; no external resistors or 3.3 V button connections are needed.

### Red and green LED circuits

| Connection | Red LED | Green LED |
|---|---|---|
| GPIO jumper | ESP D6 → A15 | ESP D0 → A23 |
| Resistor leg 1 | B15 | B23 |
| Resistor leg 2 | B18 | B26 |
| LED long leg (+) | C18 | C26 |
| LED short leg (−) | C19 | C27 |
| Ground jumper | D19 → negative rail | D27 → negative rail |

Each 220 Ω resistor is in series with its respective LED. Resistors have no polarity. For a four-band 220 Ω resistor, the colours are red, red, brown, gold (5% tolerance); red, red, orange, gold is 22 kΩ, not 220 Ω. A 330 Ω resistor is an acceptable alternative for a reproduction, but this build uses 220 Ω for both. Do not share one resistor or connect a bare LED directly to a GPIO.

## 3. Power and safety checks

- Power the ESP8266 from USB. Use its regulated 3.3 V output for the OLED and RTC; do not use VIN/5 V for these I²C connections.
- Keep I²C pull-ups at 3.3 V or lower. All grounds must be common.
- Check RTC module and coin-cell compatibility: some ZS-042 modules have a charging circuit. Never charge a non-rechargeable CR2032. Remove the cell for initial powered testing if compatibility is unknown.
- Keep the buzzer disconnected until its voltage, current and driver requirements are verified.
- Confirm neither LED has a bypass around its resistor. Check power-to-ground for unintended shorts before reconnecting USB.
- If the OLED is absent but RTC appears, check OLED VDD, GND, SCK and SDA and test it alone if necessary.

## 4. Button operation

| Gesture | Behavior |
|---|---|
| Home: short SET | Acknowledge a due reminder |
| Home: hold SET ~0.8 s | Open settings |
| Home: short CHANGE | Toggle information page |
| Home: hold CHANGE | Main page |
| Menu: SET | Select |
| Menu: CHANGE / hold CHANGE | Next / previous |
| Editor: SET | Next field |
| Editor: CHANGE / hold CHANGE | Increment / decrement with repeat |
| Editor: both briefly | Back |
| Settings: both held 1 s | Cancel drafts |
| Settings: hold SET | Save and exit |

Menu options: Set Reminder, Set Clock, Set Date, Test Reminder, Exit. Idle timeout: 60 seconds. See [README.md](README.md) for behavior when a real reminder becomes due and [docs/TESTING.md](docs/TESTING.md) for verification.
