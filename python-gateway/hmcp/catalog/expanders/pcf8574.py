from __future__ import annotations

from ..base import DeviceMetadata, I2CDevice
from ..registry import register


@register
class PCF8574(I2CDevice):
  metadata = DeviceMetadata(
    key="pcf8574",
    name="PCF8574 8-bit I/O Expander",
    category="expanders",
    interfaces=("i2c",),
    description="Quasi-bidirectional 8-bit remote I/O expander",
    default_address=0x20,
    candidate_addresses=tuple(range(0x20, 0x28)) + tuple(range(0x38, 0x40)),
  )

  async def write_port(self, value: int) -> None:
    if not 0 <= value <= 0xFF:
      raise ValueError("value must be 0..255")
    await self.write(bytes([value]))

  async def read_port(self) -> int:
    data = await self.read(1)
    return data[0]

  async def write_pin(self, pin: int, high: bool, shadow: int = 0xFF) -> int:
    if not 0 <= pin <= 7:
      raise ValueError("pin must be 0..7")
    value = (shadow | (1 << pin)) if high else (shadow & ~(1 << pin))
    await self.write_port(value)
    return value
