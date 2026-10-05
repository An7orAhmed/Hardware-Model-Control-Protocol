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
CMD_TIMER_START = 0x0601
CMD_TIMER_STOP = 0x0602
CMD_I2C_INIT = 0x0701
CMD_I2C_WRITE = 0x0702
CMD_I2C_READ = 0x0703
CMD_I2C_WRITE_READ = 0x0704
CMD_SPI_INIT = 0x0801
CMD_SPI_TRANSFER = 0x0802
CMD_UART_INIT = 0x0901
CMD_UART_WRITE = 0x0902
CMD_UART_READ = 0x0903
CMD_GPIO_WATCH = 0x0B01
CMD_GPIO_UNWATCH = 0x0B02
EVENT_TIMER = 0x0B80
EVENT_GPIO_EDGE = 0x0B81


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


@dataclass(slots=True)
class HMCPEvent:
  cmd: int
  name: str
  payload: bytes
  timer_id: int | None = None
  pin: int | None = None
  value: int | None = None
  timestamp_ms: int | None = None


class HMCPClient:
  def __init__(self, transport: Transport, timeout: float = 2.0):
    self.transport = transport
    self.timeout = timeout
    self.seq = 0
    self.lock = asyncio.Lock()
    self.device: DeviceInfo | None = None
    self.descriptor: DescriptorSummary | None = None
    self.events: asyncio.Queue[HMCPEvent] = asyncio.Queue(maxsize=64)

  async def open(self) -> None:
    await self.transport.open()

  async def close(self) -> None:
    await self.transport.close()

  def next_seq(self) -> int:
    self.seq = (self.seq + 1) & 0xFF
    return self.seq

  def _decode_event(self, packet: Packet) -> HMCPEvent:
    if packet.cmd == EVENT_TIMER and len(packet.payload) == 5:
      timer_id = packet.payload[0]
      timestamp_ms = struct.unpack_from("<I", packet.payload, 1)[0]
      return HMCPEvent(packet.cmd, "timer", packet.payload, timer_id=timer_id, timestamp_ms=timestamp_ms)
    if packet.cmd == EVENT_GPIO_EDGE and len(packet.payload) == 6:
      pin = packet.payload[0]
      value = packet.payload[1]
      timestamp_ms = struct.unpack_from("<I", packet.payload, 2)[0]
      return HMCPEvent(packet.cmd, "gpio_edge", packet.payload, pin=pin, value=value, timestamp_ms=timestamp_ms)
    return HMCPEvent(packet.cmd, f"event_0x{packet.cmd:04X}", packet.payload)

  def _stash_event(self, packet: Packet) -> None:
    event = self._decode_event(packet)
    if self.events.full():
      try:
        self.events.get_nowait()
      except asyncio.QueueEmpty:
        pass
    self.events.put_nowait(event)

  async def request(self, cmd: int, payload: bytes = b"") -> bytes:
    async with self.lock:
      seq = self.next_seq()
      req = encode(Packet(flags=0x00, seq=seq, cmd=cmd, payload=payload))
      await self.transport.write(req)
      loop = asyncio.get_running_loop()
      deadline = loop.time() + self.timeout

      while True:
        remaining = deadline - loop.time()
        if remaining <= 0:
          raise TimeoutError(f"HMCP command 0x{cmd:04X} timed out")
        raw = await asyncio.wait_for(self.transport.read_packet(), remaining)
        res = decode(raw)
        if res.is_event:
          self._stash_event(res)
          continue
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

  async def next_event(self, timeout: float | None = None) -> HMCPEvent:
    try:
      return self.events.get_nowait()
    except asyncio.QueueEmpty:
      pass

    wait = self.timeout if timeout is None else timeout
    async with self.lock:
      loop = asyncio.get_running_loop()
      deadline = loop.time() + wait
      while True:
        remaining = deadline - loop.time()
        if remaining <= 0:
          raise TimeoutError("no HMCP event received")
        packet = decode(await asyncio.wait_for(self.transport.read_packet(), remaining))
        if packet.is_event:
          return self._decode_event(packet)
        raise HMCPError(f"unexpected non-event packet 0x{packet.cmd:04X}")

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

  async def gpio_watch(self, pin: int, edge: int = 3) -> None:
    self.require(Capability.INTERRUPT)
    if pin < 0 or pin > 0xFF or edge not in (1, 2, 3):
      raise ValueError("pin must fit u8 and edge must be 1=rising, 2=falling, or 3=change")
    await self.request(CMD_GPIO_WATCH, struct.pack("<BB", pin, edge))

  async def gpio_unwatch(self, pin: int) -> None:
    self.require(Capability.INTERRUPT)
    if pin < 0 or pin > 0xFF:
      raise ValueError("pin must fit u8")
    await self.request(CMD_GPIO_UNWATCH, struct.pack("<B", pin))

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

  async def timer_start(self, timer_id: int, period_ms: int, periodic: bool = False) -> None:
    self.require(Capability.TIMER)
    if timer_id < 0 or timer_id > 0xFF or period_ms <= 0 or period_ms > 0xFFFFFFFF:
      raise ValueError("invalid timer_id or period_ms")
    await self.request(CMD_TIMER_START, struct.pack("<BIB", timer_id, period_ms, int(periodic)))

  async def timer_stop(self, timer_id: int) -> None:
    self.require(Capability.TIMER)
    if timer_id < 0 or timer_id > 0xFF:
      raise ValueError("timer_id must fit u8")
    await self.request(CMD_TIMER_STOP, struct.pack("<B", timer_id))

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
    if bus < 0 or bus > 0xFF:
      raise ValueError("bus must be in range 0..255")
    if baud <= 0 or baud > 0xFFFFFFFF:
      raise ValueError("baud must be in range 1..4294967295")
    if data_bits < 5 or data_bits > 9:
      raise ValueError("data_bits must be in range 5..9")
    if stop_bits not in (1, 2):
      raise ValueError("stop_bits must be 1 or 2")
    if parity not in (0, 1, 2):
      raise ValueError("parity must be 0=none, 1=even, or 2=odd")
    await self.request(CMD_UART_INIT, struct.pack("<BIBBB", bus, baud, data_bits, stop_bits, parity))

  async def uart_write(self, bus: int, data: bytes) -> None:
    self.require(Capability.UART)
    if bus < 0 or bus > 0xFF:
      raise ValueError("bus must be in range 0..255")
    if len(data) > 255:
      raise ValueError("UART write is limited to 255 bytes per HMCP request")
    await self.request(CMD_UART_WRITE, struct.pack("<B", bus) + data)

  async def uart_read(self, bus: int, length: int) -> bytes:
    self.require(Capability.UART)
    if bus < 0 or bus > 0xFF:
      raise ValueError("bus must be in range 0..255")
    if length < 0 or length > 255:
      raise ValueError("UART read length must be in range 0..255")
    return await self.request(CMD_UART_READ, struct.pack("<BH", bus, length))

  async def raw(self, cmd: int, payload: bytes = b"") -> bytes:
    return await self.request(cmd, payload)
