## Overview

* Driver: SSD1306 (1 bit per pixel)
* Product URL: [Adafruit 4440](https://www.adafruit.com/product/4440)
* Display: OLED
* Resolution: 128x32
* Pins: `SDA`, `SCL`, `Reset`, `GND`, `3Vo` and `VIN`
* I2C address (7-bit): `0x3C`
* Note: My unit actually arrived defective (green LED on but not reachable via I2C). The fix was to reflow the ribbon connections on the backside of the PCB.