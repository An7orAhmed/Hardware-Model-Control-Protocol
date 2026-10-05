from __future__ import annotations

import asyncio

from ..base import DeviceMetadata, I2CDevice
from ..registry import register


@register
class AT24Cxx(I2CDevice):
  metadata = DeviceMetadata(
    key="at24cxx",
    name="AT24Cxx I2C EEPROM",
    category="chips",
    interfaces=("i2c",),
    description="Generic AT24/24Cxx EEPROM driver with configurable address width and page size",
    default_address=0x50,
    candidate_addresses=tuple(range(0x50, 0x58)),
  )

  def __init__(self, client, address_bytes: int = 2, page_size: int = 32, write_cycle_ms: int = 5, **config):
    super().__init__(client, **config)
    if address_bytes not in (1, 2):
      raise ValueError("address_bytes must be 1 or 2")
    if page_size <= 0:
      raise ValueError("page_size must be positive")
    self.address_bytes = address_bytes
    self.page_size = page_size
    self.write_cycle_ms = write_cycle_ms

  def _addr(self, offset: int) -> bytes:
    if offset < 0 or offset >= (1 << (8 * self.address_bytes)):
      raise ValueError("EEPROM offset is outside configured address width")
    return offset.to_bytes(self.address_bytes, "big")

  async def read_bytes(self, offset: int, length: int) -> bytes:
    if length < 0:
      raise ValueError("length must be non-negative")
    out = bytearray()
    while length:
      chunk = min(length, 32)
      out.extend(await self.write_read(self._addr(offset), chunk))
      offset += chunk
      length -= chunk
    return bytes(out)

  async def write_bytes(self, offset: int, data: bytes) -> None:
    view = memoryview(data)
    pos = 0
    while pos < len(view):
      page_left = self.page_size - (offset % self.page_size)
      max_payload = 32 - self.address_bytes
      n = min(len(view) - pos, page_left, max_payload)
      await self.write(self._addr(offset) + bytes(view[pos:pos + n]))
      await asyncio.sleep(self.write_cycle_ms / 1000.0)
      pos += n
      offset += n
