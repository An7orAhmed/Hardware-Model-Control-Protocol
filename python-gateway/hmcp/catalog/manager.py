from __future__ import annotations

import inspect
from typing import Any

from .discovery import I2CDiscovery
from .registry import create, list_devices


_ALLOWED_OPERATIONS: dict[str, tuple[str, ...]] = {
  "mpu6050": ("initialize", "who_am_i", "read_motion"),
  "ssd1306": ("initialize", "set_contrast", "invert", "write_framebuffer", "clear"),
  "pcf8574": ("write_port", "read_port", "write_pin"),
  "at24cxx": ("read_bytes", "write_bytes"),
}


def _decode_args(args: dict[str, Any]) -> dict[str, Any]:
  result: dict[str, Any] = {}
  for key, value in args.items():
    if key.endswith("_hex"):
      try:
        result[key[:-4]] = bytes.fromhex(str(value))
      except ValueError as e:
        raise ValueError(f"{key} must contain valid hexadecimal bytes") from e
    else:
      result[key] = value
  return result


def _encode_result(value: Any) -> Any:
  if isinstance(value, bytes):
    return {"data_hex": value.hex().upper(), "length": len(value)}
  if isinstance(value, bytearray):
    data = bytes(value)
    return {"data_hex": data.hex().upper(), "length": len(data)}
  return value


class DeviceManager:
  def __init__(self, client):
    self.client = client
    self._instances: dict[tuple[str, str], Any] = {}
    self.discovery = I2CDiscovery(client)

  def catalog(self) -> list[dict[str, Any]]:
    rows = list_devices()
    for row in rows:
      row["operations"] = list(_ALLOWED_OPERATIONS.get(row["key"], ()))
    return rows

  def _instance(self, key: str, config: dict[str, Any]):
    cache_key = (key, repr(sorted(config.items())))
    if cache_key not in self._instances:
      self._instances[cache_key] = create(key, self.client, **config)
    return self._instances[cache_key]

  async def call(self, key: str, operation: str, config: dict[str, Any] | None = None, args: dict[str, Any] | None = None) -> Any:
    allowed = _ALLOWED_OPERATIONS.get(key)
    if not allowed or operation not in allowed:
      raise ValueError(f"unsupported operation '{operation}' for catalog device '{key}'")
    device = self._instance(key, config or {})
    fn = getattr(device, operation)
    result = fn(**_decode_args(args or {}))
    if inspect.isawaitable(result):
      result = await result
    return _encode_result(result)

  async def i2c_scan(self, bus: int = 0, speed_hz: int = 100000, start: int = 0x08, end: int = 0x77) -> dict[str, Any]:
    return await self.discovery.scan_and_identify(bus, speed_hz, start, end)

  async def i2c_identify(self, address: int, bus: int = 0, speed_hz: int = 100000) -> dict[str, Any]:
    return await self.discovery.identify_address(address, bus, speed_hz)
