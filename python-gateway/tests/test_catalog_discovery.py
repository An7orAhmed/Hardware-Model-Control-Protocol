import asyncio

from hmcp.catalog.discovery import I2CDiscovery
from hmcp.client import HMCPError


class FakeClient:
  def __init__(self):
    self.addresses = {0x3C, 0x68}
    self.inits = []
    self.writes = []

  async def i2c_init(self, bus, speed_hz):
    self.inits.append((bus, speed_hz))

  async def i2c_write(self, bus, address, data):
    self.writes.append((bus, address, bytes(data)))
    if address not in self.addresses:
      raise HMCPError("NACK")

  async def i2c_write_read(self, bus, address, write_data, read_length):
    if address == 0x68 and bytes(write_data) == b"\x75" and read_length == 1:
      return b"\x68"
    raise HMCPError("unsupported fake probe")


def test_scan_and_identify_catalog_devices():
  async def run():
    client = FakeClient()
    result = await I2CDiscovery(client).scan_and_identify(start=0x3C, end=0x68)
    assert result["addresses"] == [0x3C, 0x68]

    display = next(item for item in result["devices"] if item["address"] == 0x3C)
    assert display["best_match"]["key"] == "ssd1306"
    assert display["best_match"]["confidence_label"] == "low"

    imu = next(item for item in result["devices"] if item["address"] == 0x68)
    assert imu["best_match"]["key"] == "mpu6050"
    assert imu["best_match"]["confidence_label"] == "high"
    assert imu["best_match"]["details"]["who_am_i"] == 0x68

    # Address scans must use empty writes only; device-specific identification is read-only.
    assert all(data == b"" for _, _, data in client.writes)

  asyncio.run(run())


def test_identify_requires_address_ack():
  async def run():
    result = await I2CDiscovery(FakeClient()).identify_address(0x50)
    assert result["responding"] is False
    assert result["identified"] is False
    assert result["candidates"] == []

  asyncio.run(run())
