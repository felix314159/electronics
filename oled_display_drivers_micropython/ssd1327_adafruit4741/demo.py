"""Adafruit 4741 OLED demo for Pico 2 W, using the factory I2C jumpers.

Pico header pin 6 (GP4) -> Data, pin 7 (GP5) -> Clk,
pin 36 (3V3 OUT) -> VIN, pin 8 (GND) -> GND.
Leave A0/DC, Rst, CS and 3Vo open for the default four-wire setup.
"""

from machine import I2C, Pin
from time import sleep_ms, ticks_diff, ticks_ms

from ssd1327 import SSD1327


def grayscale_chart(oled):
    oled.fill(0)
    oled.text("SSD1327", 36, 5, 15)
    oled.text("128 x 128", 28, 20, 10)
    oled.rect(7, 40, 114, 54, 8)
    for shade in range(16):
        oled.fill_rect(8 + shade * 7, 41, 7, 52, shade)
    oled.text("0", 8, 98, 12)
    oled.text("15", 104, 98, 12)
    oled.text("16 gray levels", 8, 115, 15)
    oled.show()


def moonrise(oled):
    for step in range(25):
        oled.fill(1)
        for x, y in ((8, 21), (20, 49), (43, 30), (61, 10), (89, 22), (116, 16)):
            oled.pixel(x, y, 11)
        moon_x, moon_y = 32 + step, 88 - 2 * step
        oled.ellipse(moon_x, moon_y, 17, 17, 15, True)
        oled.ellipse(moon_x - 6, moon_y - 3, 4, 3, 11, True)
        oled.ellipse(moon_x + 5, moon_y + 6, 3, 3, 13, True)
        for x in range(oled.width):
            ridge = 61 + abs(x % 72 - 36)
            front = 87 + abs((x + 13) % 50 - 25) // 2
            oled.vline(x, ridge, 128 - ridge, 7)
            oled.vline(x, front, 128 - front, 3)
        oled.text("Moonrise", 32, 112, 15)
        oled.show()
        sleep_ms(45)


def brightness_sweep(oled):
    oled.fill(0)
    oled.text("Brightness", 24, 10, 15)
    oled.fill_rect(16, 30, 96, 64, 15)
    print("Sweeping panel contrast from 0 to 255")
    for level in range(256):
        start = ticks_ms()
        oled.fill_rect(28, 106, 72, 8, 0)
        oled.text("%3d / 255" % level, 28, 106, 15)
        oled.contrast(level)
        if level == 0:
            oled.show()
        else:
            oled.show(106, 113)  # Only the eight counter rows changed.
        # Include I2C transfer time in the interval between brightness steps.
        interval_ms = 675 if level in (0, 255) else 52
        sleep_ms(max(0, interval_ms - ticks_diff(ticks_ms(), start)))


def main():
    bus = I2C(0, sda=Pin(4), scl=Pin(5), freq=400_000)
    sleep_ms(100)
    devices = bus.scan()
    print("I2C addresses:", [hex(address) for address in devices])
    for address in (0x3d, 0x3c):
        if address in devices:
            break
    else:
        raise OSError("SSD1327 missing at 0x3D/0x3C. Check wiring and J1/J2.")

    oled = SSD1327(bus, address)
    grayscale_chart(oled)
    sleep_ms(2500)
    moonrise(oled)
    sleep_ms(1000)
    print("Inverting the moonlit scene")
    oled.text("Inverted", 32, 101, 15)
    oled.show()
    oled.invert(True)
    sleep_ms(3000)
    oled.invert(False)

    brightness_sweep(oled)

    oled.fill(0)
    oled.text("End of demo", 20, 60, 15)
    oled.show()
    print("End of demo")


if __name__ == "__main__":
    main()
