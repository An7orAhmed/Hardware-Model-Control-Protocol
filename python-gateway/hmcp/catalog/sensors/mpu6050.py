from __future__ import annotations

import struct

from ..base import DeviceMetadata, I2CDevice, ProbeResult
from ..registry import register


@register
class MPU6050(I2CDevice):
  metadata = DeviceMetadata(
    key="mpu6050",
    name="MPU6050 6-axis IMU",
    category="sensors",
    interfaces=("i2c",),
    description="3-axis accelerometer + 3-axis gyroscope + temperature sensor",
    default_address=0x68,
    candidate_addresses=(0x68, 0x69),
  )

  @classmethod
  async def safe_probe(cls, client, bus: int, address: int, speed_hz: int = 100000) -> ProbeResult:
    if address not in cls.metadata.candidate_addresses:
      return ProbeResult(False, 0.0, "address is not an MPU6050 address")
    try:
      await client.i2c_init(bus, speed_hz)
      data = await client.i2c_write_read(bus, address, bytes([0x75]), 1)
    except Exception as e:
      return ProbeResult(False, 0.0, f"WHO_AM_I read failed: {e}")
    if len(data) != 1:
      return ProbeResult(False, 0.0, "WHO_AM_I returned an invalid length")
    who = data[0]
    matched = who in (0x68, 0x69)
    return ProbeResult(matched, 0.99 if matched else 0.0, f"read-only WHO_AM_I register returned 0x{who:02X}", {"who_am_i": who})

  async def initialize(self) -> dict:
    await self.write(bytes([0x6B, 0x00]))
    who = await self.who_am_i()
    return {"who_am_i": who, "ok": who in (0x68, 0x69)}

  async def who_am_i(self) -> int:
    data = await self.write_read(bytes([0x75]), 1)
    return data[0]

  async def read_motion(self) -> dict:
    data = await self.write_read(bytes([0x3B]), 14)
    if len(data) != 14:
      raise RuntimeError("MPU6050 returned incomplete motion frame")
    ax, ay, az, temp, gx, gy, gz = struct.unpack(">hhhhhhh", data)
    return {
      "accel_g": {"x": ax / 16384.0, "y": ay / 16384.0, "z": az / 16384.0},
      "gyro_dps": {"x": gx / 131.0, "y": gy / 131.0, "z": gz / 131.0},
      "temperature_c": temp / 340.0 + 36.53,
      "raw": {"ax": ax, "ay": ay, "az": az, "temp": temp, "gx": gx, "gy": gy, "gz": gz},
    }
