"""MicroPython I2C driver for the Adafruit 4741 128x128 grayscale OLED.

Draw with FrameBuffer methods using shades 0 (black) to 15 (white).
Call show() to send the drawing to the panel.
"""

import framebuf
from time import sleep_ms


class SSD1327(framebuf.FrameBuffer):
    width = 128
    height = 128

    def __init__(self, i2c, address=0x3d):
        self.i2c = i2c
        self.address = address
        pixels = bytearray(self.width * self.height // 2)
        super().__init__(pixels, self.width, self.height, framebuf.GS4_HMSB)
        self._pixels = memoryview(pixels)

        sleep_ms(100)  # Allow the breakout's power-on reset to finish.
        self._command(
            0xfd, 0x12,  # Unlock commands
            0xae, 0x2e,  # Display off, scrolling off
            0xa0, 0x51,  # Horizontal addressing, even x in the high nibble
            0xa1, 0x00,  # First display line
            0xa2, 0x00,  # Vertical offset
            0xa8, 0x7f,  # Drive all 128 rows
            0xab, 0x01,  # Enable internal regulator
            0xb1, 0x11,  # Phase lengths
            0xb3, 0x00,  # Display clock
            0xb6, 0x04,  # Second precharge period
            0xbc, 0x08,  # Precharge voltage
            0xbe, 0x0f,  # COM deselect voltage
            0xd5, 0x62,  # Second precharge and external VSL
            0xb9,        # Built-in linear grayscale table
            0x81, 0x80,  # Initial contrast
            0xa4,        # Normal grayscale display
        )
        self.show()
        self._command(0xaf)
        sleep_ms(100)

    def _command(self, *values):
        self.i2c.writeto(self.address, b'\x00' + bytes(values))

    def show(self, first_row=0, last_row=127):
        """Refresh the whole panel or an inclusive range of framebuffer rows."""
        if not 0 <= first_row <= last_row < self.height:
            raise ValueError('row range must be within 0..127')
        self._command(0x15, 0, 63, 0x75, first_row, last_row)
        row_bytes = self.width // 2
        end = (last_row + 1) * row_bytes
        # Each 256-byte transfer fits the Pico I2C timeout even at 100 kHz.
        for start in range(first_row * row_bytes, end, 256):
            chunk = self._pixels[start:min(start + 256, end)]
            self.i2c.writevto(self.address, (b'\x40', chunk))

    def contrast(self, level):
        """Set the panel-wide contrast from 0 (dimmest) to 255."""
        if not 0 <= level <= 255:
            raise ValueError('contrast must be in the range 0..255')
        self._command(0x81, level)

    def invert(self, enabled):
        """Reverse the displayed shades immediately, preserving the drawing."""
        self._command(0xa7 if enabled else 0xa4)
