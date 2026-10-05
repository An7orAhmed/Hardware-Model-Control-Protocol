from __future__ import annotations

from ..base import DeviceMetadata, I2CDevice
from ..registry import register


@register
class SSD1306(I2CDevice):
  metadata = DeviceMetadata(
    key="ssd1306",
    name="SSD1306 OLED Display",
    category="displays",
    interfaces=("i2c",),
    description="Monochrome OLED controller with common 128x64 initialization and framebuffer writes",
    default_address=0x3C,
    candidate_addresses=(0x3C, 0x3D),
  )

  def __init__(self, client, width: int = 128, height: int = 64, **config):
    super().__init__(client, **config)
    if width <= 0 or height <= 0 or height % 8:
      raise ValueError("height must be a positive multiple of 8")
    self.width = width
    self.height = height

  async def command(self, *values: int) -> None:
    data = bytes([0x00, *[v & 0xFF for v in values]])
    await self.write(data)

  async def initialize(self) -> None:
    seq = [
      0xAE, 0xD5, 0x80, 0xA8, self.height - 1, 0xD3, 0x00, 0x40,
      0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12 if self.height == 64 else 0x02,
      0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF,
    ]
    await self.command(*seq)

  async def set_contrast(self, value: int) -> None:
    if not 0 <= value <= 255:
      raise ValueError("contrast must be 0..255")
    await self.command(0x81, value)

  async def invert(self, enabled: bool) -> None:
    await self.command(0xA7 if enabled else 0xA6)

  async def write_framebuffer(self, data: bytes) -> None:
    expected = self.width * self.height // 8
    if len(data) != expected:
      raise ValueError(f"framebuffer must contain exactly {expected} bytes")
    await self.command(0x21, 0, self.width - 1, 0x22, 0, self.height // 8 - 1)
    for pos in range(0, len(data), 31):
      await self.write(bytes([0x40]) + data[pos:pos + 31])

  async def clear(self) -> None:
    await self.write_framebuffer(bytes(self.width * self.height // 8))
