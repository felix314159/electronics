"""Adafruit 4440 OLED demo for Pico 2 W, SDA=GP4 and SCL=GP5."""

from machine import I2C, Pin
from time import sleep_ms, ticks_diff, ticks_ms

from ssd1306 import SSD1306


def dither_chart(oled):
    # A repeating 4x4 Bayer pattern gives each band a different density.
    bayer = ((0, 8, 2, 10), (12, 4, 14, 6),
             (3, 11, 1, 9), (15, 7, 13, 5))
    oled.fill(0)
    oled.text("SSD1306 128x32", 8, 0, 1)
    oled.rect(7, 9, 114, 14, 1)
    for x in range(8, 120):
        shade = (x - 8) // 7
        threshold = (shade * 16 + 7) // 15  # Solid black and white endpoints
        for y in range(10, 22):
            if bayer[y % 4][x % 4] < threshold:
                oled.pixel(x, y, 1)
    oled.text("0", 8, 24, 1)
    oled.text("Dither", 40, 24, 1)
    oled.text("15", 104, 24, 1)
    oled.show()


def moonrise(oled):
    for step in range(25):
        oled.fill(0)
        for x, y in ((8, 4), (20, 10), (43, 3), (61, 2), (89, 6), (116, 4)):
            oled.pixel(x, y, 1)
        moon_x, moon_y = 32 + step, 17 - step // 2
        oled.ellipse(moon_x, moon_y, 5, 5, 1, True)
        oled.ellipse(moon_x - 2, moon_y - 1, 1, 1, 0, True)
        oled.pixel(moon_x + 2, moon_y + 2, 0)
        for x in range(oled.width):
            ridge = 13 + abs(x % 72 - 36) // 4
            front = 22 + abs((x + 13) % 50 - 25) // 12
            oled.vline(x, ridge, front - ridge, 1)
            oled.vline(x, front, oled.height - front, 0)
        oled.text("Moonrise", 32, 24, 1)
        oled.show()
        sleep_ms(45)


def brightness_sweep(oled):
    oled.fill(0)
    oled.text("Brightness", 24, 0, 1)
    oled.fill_rect(16, 10, 96, 12, 1)
    print("Sweeping panel contrast from 0 to 255")
    for level in range(256):
        start = ticks_ms()
        oled.fill_rect(28, 24, 72, 8, 0)
        oled.text("%3d / 255" % level, 28, 24, 1)
        oled.contrast(level)
        oled.show()
        interval_ms = 338 if level in (0, 255) else 26
        sleep_ms(max(0, interval_ms - ticks_diff(ticks_ms(), start)))


def main():
    bus = I2C(0, sda=Pin(4), scl=Pin(5), freq=400_000)
    sleep_ms(250)
    devices = bus.scan()
    print("I2C addresses:", [hex(address) for address in devices])
    if 0x3c not in devices:
        raise OSError("Adafruit 4440 missing at 0x3c. Check VIN, GND, SDA and SCL.")

    oled = SSD1306(bus)
    dither_chart(oled)
    sleep_ms(4500)
    moonrise(oled)
    sleep_ms(1000)
    print("Inverting the moonlit scene")
    oled.fill_rect(32, 24, 64, 8, 0)
    oled.text("Inverted", 32, 24, 1)
    oled.show()
    oled.invert(True)
    sleep_ms(3000)
    oled.invert(False)

    brightness_sweep(oled)
    oled.contrast(128)
    oled.fill(0)
    oled.text("End of demo", 20, 12, 1)
    oled.show()
    print("End of demo")


if __name__ == "__main__":
    main()
