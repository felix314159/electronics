## Overview

* Driver: SH1106 (1 bit per pixel)
* Products
    * [blue monochrome SH1106G](https://www.berrybase.de/en/1.3-128x64-oled-display-sh1106-iic-i2c-interface-single-colour-blue)
    * [waveshare 1.3inch OLED (B)](https://www.waveshare.com/1.3inch-oled-b.htm)
* Display: OLED
* Resolution: 128x64
* Pins:
    * SH1106G Pins: `VCC`, `GND`, `SCL` and `SDA`. There is no need for any additional resistors.
    * Waveshare Pins: `VCC`, `GND`, `NC`, `DIN`, `CLK`, `CS`, `D/C` and `RES`
* I2C Address of both displays: `0x3C`
* Note: DST-013 is printed on the bottom of the display breakout

---

## Waveshare Instructions for I2C

While the waveshare display uses the same driver, wiring it requires a mod and is more complicated as it supports both SPI (3-wire and 4-wire) and I2C.

### Changing the resistor on the backside

Let's look at the back of the display:

![waveshare backside before mod](waveshare_backside_beforeMod.png)

You can see that there is a `BS1` and a `BS0` column. Each column has three solder pads that we refer to as rows `1`, `M` (middle) and `0`. By default, there will be a 0 ohm resistor (a wire if you will) between `M` and `0` in each column. What we need to change is only column `BS1`: Here we move the resistor from its `M` and `0` position to the `1` and `M` position. So now it should look like this:

![waveshare backside after mod](waveshare_backside_afterMod.png)

Additionally on the Pico side, we have to add a 4.7 kOhm resistor between pico pin `GP4` [data, physical pin 6] and pico pin `3V3(OUT)` [physical pin 36], we also must add a 4.7 kOhm resistor between pico pin `GP5` [clock, physical pin 7] and pico pin `3V3(OUT)` [physical pin 36]. In addition to the I2C wires, we connect `CS` to `GND`, `D/C` to `GND`, and `RES` to `GP6` [physical pin 9].