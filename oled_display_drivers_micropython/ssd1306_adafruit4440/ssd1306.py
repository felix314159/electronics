"""MicroPython I2C driver for the Adafruit 4440 128x32 monochrome OLED.

Draw with FrameBuffer methods (0 = dark, 1 = lit), then call show().
"""

import framebuf
from time import sleep_ms


class SSD1306(framebuf.FrameBuffer):
    width = 128
    height = 32

    def __init__(self, i2c, address=0x3c):
        self.i2c = i2c
        self.address = address
        pixels = bytearray(self.width * self.height // 8)
        super().__init__(pixels, self.width, self.height, framebuf.MONO_VLSB)
        self._data = (b'\x40', pixels)

        sleep_ms(250)          # Allow the breakout's power-on reset to finish.
        self._command(
            0xae,              # Display off during setup
            0xd5, 0x80,        # Default display clock
            0xa8, 0x1f,        # Multiplex 32 rows
            0xd3, 0, 0x40,     # Zero display offset and start line
            0x8d, 0x14,        # Enable internal charge pump
            0x20, 0,           # Horizontal addressing
            0xa1, 0xc8,        # Segment remap and descending COM scan
            0xda, 0x02,        # Sequential COM pins for the 128x32 glass
            0x81, 0x80,        # Initial contrast
            0xd9, 0xf1,        # Charge-pump precharge period
            0xdb, 0x20,        # VCOMH deselect level, 0.77 x VCC
            0xa4, 0xa6,        # Display RAM contents, normal polarity
            0x2e,              # Disable scrolling
        )
        self.show()
        self._command(0xaf)

    def _command(self, *values):
        self.i2c.writeto(self.address, b'\x00' + bytes(values))

    def show(self):
        """Write all 128 columns and four 8-pixel pages to display RAM."""
        self._command(0x21, 0, 127, 0x22, 0, 3)
        self.i2c.writevto(self.address, self._data)

    def contrast(self, level):
        """Set panel-wide contrast from 0 (dimmest) to 255."""
        if not 0 <= level <= 255:
            raise ValueError('contrast must be in the range 0..255')
        self._command(0x81, level)

    def invert(self, enabled):
        """Switch display polarity immediately, preserving the drawing."""
        self._command(0xa7 if enabled else 0xa6)
