# Projects

## Audio

### attiny_tda
* Simple two-wire speaker powered by Attiny85 and TDA2822M. Can play 16 different classical melodies.

### FM Radio
* Goal: Build own vibecoded FM radio using SI4825-A10-CSR and TDA 2822M in BTL mode
* Project is split into two parts so that I can step-by-step ensure certain parts work:
    * Speaker Stage (Speaker, TDA, Pot and for now an Arduino Giga as sound source)
    * FM radio Stage (takes previous project and replaces Arduino with an FM radio source)

### lm386
* Simple two-wire speaker powered by Arduino Giga and LM386. 

## Battery Tester
* Battery tester for a single AA Alkaline/NiMH battery, shows battery health on small OLED display.

## Clock
* 4-digit clock + rotary encoder for setting time + attiny85 with external 32 kHz crystal

## Coil Switching LED Indicator

* Device you hold near a coil to see if it is switching or not.

## Current Sensor
* adafruit ina219 is used with attin85 and 4 digit display to display up to 3.2 amp current usage of target circuit

## Datalogger
* Multiple sensors connected to Pico 2 W, data is broadcast to local server which runs visualization website locally.
* 2 different version of this project (the second version is an improvement as it allows wired Ethernet and software supports multiple loggers)

## Displays

* Waveshare 1.28 inch touchscreen project (micropython driver + example demo + pico 2 w bluetooth touchpad project)

## IR
* Self-built TV remote (only on/off for now) for my Panasonic tv using attiny85 and IR LED

## Magnetism

### tle4997e2

linear 5v hall sensor for easily measuring strength of nearby magnet (important announcement: i own a 11 mT and a 32 mT fridge magnet :)

### lis3mdl compass

simple compass shown on small oled screen. works surprising well unless you put a magnet very close

## Motors and Fans

### Fan Speed Control
* PWM fan speed control via attiny85 and bjt
* Non-pwm fan speed control with 555 timer and mosfet

### Servo
* Control two servo motors with your Pico

## OLED Display Drivers (Micropython)
* Contains single-file micropython drivers and a demo for various OLED displays (currently I only have displays with sh1106, ssd1306 and ssd1327 drivers)

## Other

### Attiny85 + Rotary Encoder + 4 LEDs
* Use rotary encoder, attiny85 and sn74hc595 shift register to select one of four LEDs.

### Dimmable LED with 555 Timer
* Title says it all

### Ethernet SPI module driver and example code for Pico 2 W
* Title says it all, contains micropython driver

### Gameboy USB-C
* Just using a USB-C breakout and an adafruit buck (with a small mod) you can power your Gameboy Advance SP and your DS with any USB-C phone charger

### Induction LED
* Showcases how to power an LED via electromagnetic induction through magnetic coupling between two coils

### Relay Flyback
* Demonstrates why u should use flyback diodes when working with e.g. relays. Requires an oscilloscope so that you can see the demonstrated effect.

### Wired Mouse to Bluetooth Mouse Adapter
* You can use your Pico 2 W to turn your wired mouse into a bluetooth mouse, here I did it for the Zowie FK1+


## Storage

* Adafruit microSD micropython driver (uses SDIO mode on pico 2 w)
* Adafruit FRAM (1895) micropython driver with demo and benchmark
* Adafruit NOR (5636) micropython driver with demo and benchmark, littlefs2 support
* Adafruit 4701 (EEPROM, NFC tag with I2C connector) micropython driver with NDEF-record demo

## Temp Alarm
* Attiny and DS18B20 powered active buzzer alarm that beeps at target temp or above (here 34 degrees celsius)
