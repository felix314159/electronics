"""MicroPython I2C driver for the 128x64 SH1106G OLED.

Draw with FrameBuffer methods (0 = dark, 1 = lit), then call show().
"""

import framebuf
from time import sleep_ms


class SH1106(framebuf.FrameBuffer):
    width = 128
    height = 64

    def __init__(self, i2c, address=0x3c):
        self.i2c = i2c
        self.address = address
        pixels = bytearray(self.width * self.height // 8)
        super().__init__(pixels, self.width, self.height, framebuf.MONO_VLSB)
        view = memoryview(pixels)
        self._pages = [view[pos:pos + self.width]
                       for pos in range(0, len(pixels), self.width)]

        sleep_ms(250)
        self._command(
            0xae,              # Display off during setup
            0xd5, 0x80,        # Display clock
            0xa8, 0x3f,        # 64 multiplexed rows
            0xd3, 0, 0x40,     # Zero vertical offset and start line
            0xad, 0x8b,        # Enable internal DC/DC converter
            0xa1, 0xc8,        # Segment and row orientation
            0xda, 0x12,        # COM pin layout
            0x81, 0x80,        # Initial contrast
            0xd9, 0x1f,        # Precharge period
            0xdb, 0x40, 0x33,  # Common voltage and pump voltage
            0xa4, 0xa6,        # Display RAM contents, normal polarity
        )
        sleep_ms(100)
        self.show()
        self._command(0xaf)

    def _command(self, *values):
        self.i2c.writeto(self.address, b'\x00' + bytes(values))

    def show(self):
        """Send all eight pages to the panel."""
        for page, data in enumerate(self._pages):
            # Visible pixels occupy columns 2 through 129 of the 132-column RAM.
            self._command(0xb0 | page, 0x02, 0x10)
            self.i2c.writevto(self.address, (b'\x40', data))

    def contrast(self, level):
        """Set the panel-wide contrast from 0 (dimmest) to 255."""
        if not 0 <= level <= 255:
            raise ValueError('contrast must be in the range 0..255')
        self._command(0x81, level)

    def invert(self, enabled):
        """Switch display polarity immediately, preserving the drawing."""
        self._command(0xa7 if enabled else 0xa6)
