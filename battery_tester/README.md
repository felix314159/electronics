# Single-AA battery tester (Alkaline + NiMH)

![Wiring](./breadboard.png)

---

![NiMH neutral](./nimh.png)

![Alkaline happE](./alk.png)

---

This project is a simple battery tester that tells you the battery voltage under 5 Ohm load (only tested for a brief moment) and tells you the measured voltage and emoji happiness derivation via an OLED display. You can bridge two pins to set whether you are measuring Alkaline or NiMH, and there also are two pins that you can connect if you want to re-calibrate the battery tester itself (e.g. after changing your 5V power source to another 5V power source, or when you keep moving between rooms that greatly differ in temperature). The power source I use is just a USB-C breakout that provides me around 5.2V via any phone charger.

## Programming the ATtiny85 + Calibration procedure


### Programming

* Select 8 MHz internal clock with millis enabled and burn the bootloader, then flash the firmware

### Calibration

* Probably the most time-consuming part of this entire project for me. Originally I had this circuit without any voltage reference (and without the 3.3k ohm res), but the measurements of the battery voltage under load were slightly inaccurate, so I wanted to add such a reference to improve that. The underlying issue is that a '5V power source' might be 5.0V, 5.1V or 5.2V and this affects the battery readings. The most elegant+simple fix that actually ended up working is the current design where you have the two header pins `i7` and `i10`: Before you turn on the device for the for time, make sure no battery is inserted and remove the bridge `j13`-`j14` which toggles Alkaline/NiMH, then connect a wire between `i7` and `i10` and turn on the device: The attiny will calibrate itself and store the config in its EEPROM (so it survives when u remove the power). Once the power is off, you remove that `i7` to `i10` wire and turn on the device. You can now insert a battery (you can do it while the device is powered, the OLED will always tell you insert Alkaline/NiMH depending on whether you added the bridge or not) or it will show you the result of the measurement (which happens automatically and is very fast / instant). I feel like with this setup the measurement results are a bit more accurate than with the old firmware (which I have never published, but in that firmware you had to hardcode a value like 5120 when your 5V power source was actually 5.12V, it was ugly and now that is replaced with the automatic calibration). You do not have to re-run the calibration ever, but you probably should do it when you have changed your power supply and care about precise measurements.

## Parts

| Ref | Part |
|---|---|
| MCU | ATtiny85 |
| U1, OLED | SSD1327 Adafruit 4741 128×128 OLED |
| U2 | 1x LM4040BIZ-4.1/NOPB, 4.096 V voltage reference |
| Q1 | 1x IRLZ44N Mosfet |
| R3, R5 | 2x 100 kΩ resistor |
| R6 | 1x 10 kΩ resistor |
| R4 | 1x 4.7 kΩ resistor |
| R7 | 1x 3.3 kΩ |
| R2 | 1x 330 Ω gate resistor |
| R1 | 1x 5 Ω, 2W+ load resistor (don't just use any cheap resistor here) |
| C1 | 1x 100 nF ceramic |
| Holder, supply, header pins (H1, H2) and bridge | 1xAA holder, regulated 5 V supply |

## Pinout

### LM4040 (TO-92)

You look at the flat side, pins go down. Left-to-right the pins are:

* Pin 1: Not connected here (its only documented external use is an optional connection to pin 3, which TI recommends in electrically noisy
  environments)
* Pin 2: `+`
* Pin 3: `-` (GND)

### IRLZ44N

You look at the side with text on it, pins go down. Left-to-right the pins are:

* Pin 1: Gate
* Pin 2: Drain
* Pin 3: Source

### Attiny85

```text
                    ┌──∪──┐
     RESET/PB5    1 │     │ 8    VCC      +5 V
 AA sense/ADC3    2 │     │ 7    PB2/SCL  OLED clock (ADC1 during calibration)
 Load gate/PB4    3 │     │ 6    PB1      Chemistry jumper
           GND    4 │     │ 5    PB0/SDA  OLED data
                    └─────┘
```

## Result

It was a lot of work but I am happy with the final design. You instantly can tell by the smiley emote (sad, neutral or happy) whether your battery is good or not, which does not require ultra-precise measurements. The circuit looks simple now and is easy to use, but I spent many hours debugging older designs with different firmware that ended up being a bit annoying to use to they got reworked repeatedly. I verified that the measurements are correct (less than 2% deviation) by using a precise multimeter on the same batteries under 5 Ohm load.