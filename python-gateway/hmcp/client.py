from __future__ import annotations

import asyncio
import struct
from dataclasses import dataclass

from .protocol import Packet, decode, encode
from .transport import Transport

CMD_PING = 0x0001
CMD_GET_DEVICE = 0x0100
CMD_GET_CAPS = 0x0101
CMD_GPIO_CONFIG = 0x0201
CMD_GPIO_WRITE = 0x0202
CMD_GPIO_READ = 0x0203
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


class HMCPClient:
  def __init__(self, transport: Transport, timeout: float = 2.0):
    self.transport = transport
    self.timeout = timeout
    self.seq = 0
    self.lock = asyncio.Lock()
    self.device: DeviceInfo | None = None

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

  async def discover(self) -> DeviceInfo:
    await self.ping()
    return await self.get_device()

  async def raw(self, cmd: int, payload: bytes = b"") -> bytes:
    return await self.request(cmd, payload)
