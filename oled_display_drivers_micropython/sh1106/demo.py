"""128x64 monochrome version of the SSD1327 demo, SDA=GP4 and SCL=GP5."""

from machine import I2C, Pin
from time import sleep_ms, ticks_diff, ticks_ms

from sh1106 import SH1106


def dither_chart(oled):
    # A repeating 4x4 Bayer pattern gives each band a different density.
    bayer = ((0, 8, 2, 10), (12, 4, 14, 6),
             (3, 11, 1, 9), (15, 7, 13, 5))
    oled.fill(0)
    oled.text("SH1106 128x64", 12, 0, 1)
    oled.rect(7, 14, 114, 32, 1)
    for x in range(8, 120):
        shade = (x - 8) // 7
        threshold = (shade * 16 + 7) // 15  # Solid black and white endpoints
        for y in range(15, 45):
            if bayer[y % 4][x % 4] < threshold:
                oled.pixel(x, y, 1)
    oled.text("0", 8, 51, 1)
    oled.text("Dither", 40, 51, 1)
    oled.text("15", 104, 51, 1)
    oled.show()


def moonrise(oled):
    for step in range(25):
        oled.fill(0)
        for x, y in ((8, 10), (20, 24), (43, 15), (61, 5), (89, 11), (116, 8)):
            oled.pixel(x, y, 1)
        moon_x, moon_y = 32 + step, 44 - step
        oled.ellipse(moon_x, moon_y, 9, 9, 1, True)
        oled.ellipse(moon_x - 3, moon_y - 2, 2, 2, 0, True)
        oled.ellipse(moon_x + 3, moon_y + 3, 1, 1, 0, True)
        for x in range(oled.width):
            ridge = 28 + abs(x % 72 - 36) // 2
            front = 46 + abs((x + 13) % 50 - 25) // 4
            oled.vline(x, ridge, front - ridge, 1)
            oled.vline(x, front, oled.height - front, 0)
        oled.text("Moonrise", 32, 56, 1)
        oled.show()
        sleep_ms(45)


def brightness_sweep(oled):
    oled.fill(0)
    oled.text("Brightness", 24, 0, 1)
    oled.fill_rect(16, 14, 96, 30, 1)
    print("Sweeping panel contrast from 0 to 255")
    for level in range(256):
        start = ticks_ms()
        oled.fill_rect(28, 52, 72, 8, 0)
        oled.text("%3d / 255" % level, 28, 52, 1)
        oled.contrast(level)
        oled.show()
        interval_ms = 675 if level in (0, 255) else 52
        sleep_ms(max(0, interval_ms - ticks_diff(ticks_ms(), start)))


def main():
    bus = I2C(0, sda=Pin(4), scl=Pin(5), freq=400_000)
    sleep_ms(250)
    devices = bus.scan()
    print("I2C addresses:", [hex(address) for address in devices])
    for address in (0x3c, 0x3d):
        if address in devices:
            break
    else:
        raise OSError("OLED missing at 0x3c/0x3d. Check power, SDA and SCL.")

    oled = SH1106(bus, address)
    dither_chart(oled)
    sleep_ms(2500)
    moonrise(oled)
    sleep_ms(1000)
    print("Inverting the moonlit scene")
    oled.fill_rect(32, 56, 64, 8, 0)
    oled.text("Inverted", 32, 56, 1)
    oled.show()
    oled.invert(True)
    sleep_ms(3000)
    oled.invert(False)

    brightness_sweep(oled)
    oled.contrast(128)
    oled.fill(0)
    oled.text("End of demo", 20, 28)
    oled.show()
    print("End of demo")


if __name__ == "__main__":
    main()
