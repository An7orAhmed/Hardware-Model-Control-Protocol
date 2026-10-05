from __future__ import annotations

from typing import Any

from ..client import HMCPClient, HMCPError
from .registry import classes


def _confidence_label(value: float) -> str:
  if value >= 0.9:
    return "high"
  if value >= 0.6:
    return "medium"
  if value > 0:
    return "low"
  return "none"


class I2CDiscovery:
  """Safe gateway-side I2C scanner and catalog matcher.

  Address scanning uses an empty I2C write transaction. Device-specific probes are
  restricted to each catalog driver's `safe_probe` implementation and must not
  change persistent device configuration or memory.
  """

  def __init__(self, client: HMCPClient):
    self.client = client

  async def _responds(self, bus: int, address: int) -> bool:
    try:
      await self.client.i2c_write(bus, address, b"")
      return True
    except HMCPError:
      return False

  async def scan_addresses(self, bus: int = 0, speed_hz: int = 100000, start: int = 0x08, end: int = 0x77) -> list[int]:
    if bus < 0 or bus > 0xFF:
      raise ValueError("bus must be in range 0..255")
    if speed_hz <= 0:
      raise ValueError("speed_hz must be positive")
    if start < 0x08 or end > 0x77 or start > end:
      raise ValueError("I2C scan range must be within 0x08..0x77")

    await self.client.i2c_init(bus, speed_hz)
    found: list[int] = []
    for address in range(start, end + 1):
      if await self._responds(bus, address):
        found.append(address)
    return found

  async def identify_address(self, address: int, bus: int = 0, speed_hz: int = 100000, known_responding: bool = False) -> dict[str, Any]:
    if address < 0x08 or address > 0x77:
      raise ValueError("address must be a normal 7-bit I2C address in range 0x08..0x77")
    if speed_hz <= 0:
      raise ValueError("speed_hz must be positive")

    await self.client.i2c_init(bus, speed_hz)
    responding = known_responding or await self._responds(bus, address)
    if not responding:
      return {
        "address": address,
        "address_hex": f"0x{address:02X}",
        "responding": False,
        "identified": False,
        "best_match": None,
        "candidates": [],
      }

    matches: list[dict[str, Any]] = []
    for cls in classes():
      meta = cls.metadata
      if "i2c" not in meta.interfaces:
        continue
      candidates = meta.candidate_addresses or ((meta.default_address,) if meta.default_address is not None else ())
      if address not in candidates:
        continue
      probe = getattr(cls, "safe_probe", None)
      if probe is None:
        continue
      result = await probe(self.client, bus, address, speed_hz)
      if not result.matched:
        continue
      matches.append({
        "key": meta.key,
        "name": meta.name,
        "category": meta.category,
        "confidence": round(float(result.confidence), 3),
        "confidence_label": _confidence_label(float(result.confidence)),
        "evidence": result.evidence,
        "details": result.details or {},
      })

    matches.sort(key=lambda item: item["confidence"], reverse=True)
    return {
      "address": address,
      "address_hex": f"0x{address:02X}",
      "responding": True,
      "identified": bool(matches),
      "best_match": matches[0] if matches else None,
      "candidates": matches,
    }

  async def scan_and_identify(self, bus: int = 0, speed_hz: int = 100000, start: int = 0x08, end: int = 0x77) -> dict[str, Any]:
    addresses = await self.scan_addresses(bus, speed_hz, start, end)
    devices = [await self.identify_address(address, bus, speed_hz, known_responding=True) for address in addresses]
    return {
      "bus": bus,
      "speed_hz": speed_hz,
      "count": len(addresses),
      "addresses": addresses,
      "addresses_hex": [f"0x{address:02X}" for address in addresses],
      "devices": devices,
    }
