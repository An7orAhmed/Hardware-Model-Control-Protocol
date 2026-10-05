from __future__ import annotations

import asyncio
import struct
from dataclasses import dataclass

from .capabilities import Capability, has, names
from .descriptors import BusInfo, BusType, DescriptorSummary, PinInfo, decode_bus, decode_pin, decode_summary
from .protocol import Packet, decode, encode
from .transport import Transport

CMD_PING = 0x0001
CMD_GET_DEVICE = 0x0100
CMD_GET_CAPS = 0x0101
CMD_GET_DESCRIPTOR = 0x0102
CMD_GET_PIN_INFO = 0x0103
CMD_GET_BUS_INFO = 0x0104
CMD_GPIO_CONFIG = 0x0201
CMD_GPIO_WRITE = 0x0202
CMD_GPIO_READ = 0x0203
CMD_ADC_READ = 0x0301
CMD_PWM_WRITE = 0x0501
CMD_I2C_INIT = 0x0701
CMD_I2C_WRITE = 0x0702
CMD_I2C_READ = 0x0703
CMD_I2C_WRITE_READ = 0x0704
CMD_SPI_INIT = 0x0801
CMD_SPI_TRANSFER = 0x0802
CMD_UART_INIT = 0x0901
CMD_UART_WRITE = 0x0902
CMD_UART_READ = 0x0903


class HMCPError(Exception):
  pass


@dataclass(slots=True)
class DeviceInfo:
  vendor: int
  family: int
  device: int
  fw_version: int
  caps: int

  @property
  def capabilities(self) -> list[str]:
    return names(self.caps)


class HMCPClient:
  def __init__(self, transport: Transport, timeout: float = 2.0):
    self.transport = transport
    self.timeout = timeout
    self.seq = 0
    self.lock = asyncio.Lock()
    self.device: DeviceInfo | None = None
    self.descriptor: DescriptorSummary | None = None

  async def open(self) -> None:
    await self.transport.open()

  async def close(self) -> None:
    await self.transport.close()

  def next_seq(self) -> int:
    self.seq = (self.seq + 1) & 0xFF
    return self.seq

  async def request(self, cmd: int, payload: bytes = b"") -> bytes:
    async with self.lock:
      seq = self.next_seq()
      req = encode(Packet(flags=0x00, seq=seq, cmd=cmd, payload=payload))
      await self.transport.write(req)
      raw = await asyncio.wait_for(self.transport.read_packet(), self.timeout)
      res = decode(raw)
      if res.seq != seq:
        raise HMCPError(f"sequence mismatch: expected {seq}, got {res.seq}")
      if res.cmd != cmd:
        raise HMCPError(f"command mismatch: expected 0x{cmd:04X}, got 0x{res.cmd:04X}")
      if not res.payload:
        raise HMCPError("response has no status byte")
      status = res.payload[0]
      if status != 0:
        raise HMCPError(f"HMCP status 0x{status:02X}")
      return res.payload[1:]

  def require(self, cap: Capability) -> None:
    if self.device is None:
      raise HMCPError("device discovery has not completed")
    if not has(self.device.caps, cap):
      raise HMCPError(f"device does not advertise {cap.name.lower()} capability")

  async def ping(self) -> bool:
    await self.request(CMD_PING)
    return True

  async def get_device(self) -> DeviceInfo:
    body = await self.request(CMD_GET_DEVICE)
    if len(body) != 8:
      raise HMCPError("invalid GET_DEVICE response")
    vendor, family, device, fw = struct.unpack("<HHHH", body)
    caps_body = await self.request(CMD_GET_CAPS)
    if len(caps_body) != 4:
      raise HMCPError("invalid GET_CAPS response")
    caps = struct.unpack("<I", caps_body)[0]
    self.device = DeviceInfo(vendor, family, device, fw, caps)
    return self.device

  async def get_descriptor(self) -> DescriptorSummary:
    try:
      self.descriptor = decode_summary(await self.request(CMD_GET_DESCRIPTOR))
    except ValueError as e:
      raise HMCPError(str(e)) from e
    return self.descriptor

  async def get_pin_info(self, pin: int) -> PinInfo:
    if pin < 0 or pin > 0xFFFF:
      raise ValueError("pin must be in range 0..65535")
    try:
      return decode_pin(await self.request(CMD_GET_PIN_INFO, struct.pack("<H", pin)))
    except ValueError as e:
      raise HMCPError(str(e)) from e

  async def get_bus_info(self, bus_type: int | BusType, index: int = 0) -> BusInfo:
    kind = int(bus_type)
    if kind < 0 or kind > 0xFF or index < 0 or index > 0xFF:
      raise ValueError("bus type and index must fit in one byte")
    try:
      return decode_bus(await self.request(CMD_GET_BUS_INFO, struct.pack("<BB", kind, index)))
    except ValueError as e:
      raise HMCPError(str(e)) from e

  async def list_pins(self) -> list[PinInfo]:
    desc = self.descriptor or await self.get_descriptor()
    return [await self.get_pin_info(pin) for pin in range(desc.pin_count)]

  async def discover(self) -> DeviceInfo:
    await self.ping()
    dev = await self.get_device()
    try:
      await self.get_descriptor()
    except HMCPError:
      self.descriptor = None
    return dev

  async def gpio_config(self, pin: int, mode: int, pull: int = 0) -> None:
    self.require(Capability.GPIO)
    await self.request(CMD_GPIO_CONFIG, struct.pack("<BBB", pin, mode, pull))

  async def gpio_write(self, pin: int, value: bool) -> None:
    self.require(Capability.GPIO)
    await self.request(CMD_GPIO_WRITE, struct.pack("<BB", pin, int(value)))

  async def gpio_read(self, pin: int) -> int:
    self.require(Capability.GPIO)
    body = await self.request(CMD_GPIO_READ, struct.pack("<B", pin))
    if len(body) != 1:
      raise HMCPError("invalid GPIO_READ response")
    return body[0]

  async def adc_read(self, channel: int) -> int:
    self.require(Capability.ADC)
    if channel < 0 or channel > 0xFF:
      raise ValueError("channel must be in range 0..255")
    body = await self.request(CMD_ADC_READ, struct.pack("<B", channel))
    if len(body) != 2:
      raise HMCPError("invalid ADC_READ response")
    return struct.unpack("<H", body)[0]

  async def pwm_write(self, pin: int, value: int, max_value: int = 255) -> None:
    self.require(Capability.PWM)
    if pin < 0 or pin > 0xFF or max_value <= 0 or max_value > 0xFFFF or value < 0 or value > max_value:
      raise ValueError("invalid PWM pin/value/max_value")
    await self.request(CMD_PWM_WRITE, struct.pack("<BHH", pin, value, max_value))

  async def i2c_init(self, bus: int, speed_hz: int) -> None:
    self.require(Capability.I2C)
    await self.request(CMD_I2C_INIT, struct.pack("<BI", bus, speed_hz))

  async def i2c_write(self, bus: int, address: int, data: bytes) -> None:
    self.require(Capability.I2C)
    await self.request(CMD_I2C_WRITE, struct.pack("<BH", bus, address) + data)

  async def i2c_read(self, bus: int, address: int, length: int) -> bytes:
    self.require(Capability.I2C)
    return await self.request(CMD_I2C_READ, struct.pack("<BHH", bus, address, length))

  async def i2c_write_read(self, bus: int, address: int, write_data: bytes, read_length: int) -> bytes:
    self.require(Capability.I2C)
    payload = struct.pack("<BHHH", bus, address, len(write_data), read_length) + write_data
    return await self.request(CMD_I2C_WRITE_READ, payload)

  async def spi_init(self, bus: int, speed_hz: int, mode: int = 0, bit_order: int = 0) -> None:
    self.require(Capability.SPI)
    await self.request(CMD_SPI_INIT, struct.pack("<BIBB", bus, speed_hz, mode, bit_order))

  async def spi_transfer(self, bus: int, data: bytes) -> bytes:
    self.require(Capability.SPI)
    return await self.request(CMD_SPI_TRANSFER, struct.pack("<BH", bus, len(data)) + data)

  async def uart_init(self, bus: int, baud: int, data_bits: int = 8, stop_bits: int = 1, parity: int = 0) -> None:
    self.require(Capability.UART)
    await self.request(CMD_UART_INIT, struct.pack("<BIBBB", bus, baud, data_bits, stop_bits, parity))

  async def uart_write(self, bus: int, data: bytes) -> None:
    self.require(Capability.UART)
    await self.request(CMD_UART_WRITE, struct.pack("<B", bus) + data)

  async def uart_read(self, bus: int, length: int) -> bytes:
    self.require(Capability.UART)
    return await self.request(CMD_UART_READ, struct.pack("<BH", bus, length))

  async def raw(self, cmd: int, payload: bytes = b"") -> bytes:
    return await self.request(cmd, payload)
