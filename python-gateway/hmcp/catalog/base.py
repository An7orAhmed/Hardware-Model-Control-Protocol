from __future__ import annotations

from dataclasses import dataclass
from typing import Any, Protocol

from ..client import HMCPClient


@dataclass(frozen=True, slots=True)
class DeviceMetadata:
  key: str
  name: str
  category: str
  interfaces: tuple[str, ...]
  description: str
  default_address: int | None = None
  candidate_addresses: tuple[int, ...] = ()


@dataclass(frozen=True, slots=True)
class ProbeResult:
  matched: bool
  confidence: float
  evidence: str
  details: dict[str, Any] | None = None


class GatewayDevice(Protocol):
  metadata: DeviceMetadata

  def __init__(self, client: HMCPClient, **config: Any) -> None: ...


class I2CDevice:
  metadata: DeviceMetadata

  def __init__(self, client: HMCPClient, bus: int = 0, address: int | None = None, speed_hz: int = 400000, **_: Any):
    self.client = client
    self.bus = bus
    self.address = self.metadata.default_address if address is None else address
    if self.address is None:
      raise ValueError("an I2C address is required")
    self.speed_hz = speed_hz
    self._initialized = False

  async def ensure_bus(self) -> None:
    if not self._initialized:
      await self.client.i2c_init(self.bus, self.speed_hz)
      self._initialized = True

  async def write(self, data: bytes) -> None:
    await self.ensure_bus()
    await self.client.i2c_write(self.bus, self.address, data)

  async def read(self, length: int) -> bytes:
    await self.ensure_bus()
    return await self.client.i2c_read(self.bus, self.address, length)

  async def write_read(self, write_data: bytes, read_length: int) -> bytes:
    await self.ensure_bus()
    return await self.client.i2c_write_read(self.bus, self.address, write_data, read_length)

  @classmethod
  async def safe_probe(cls, client: HMCPClient, bus: int, address: int, speed_hz: int = 100000) -> ProbeResult:
    candidates = cls.metadata.candidate_addresses or ((cls.metadata.default_address,) if cls.metadata.default_address is not None else ())
    if address not in candidates:
      return ProbeResult(False, 0.0, "address is outside this device family's common I2C range")
    return ProbeResult(True, 0.35, "I2C address matches this device family's common address range; no unique read-only identity register is available")
