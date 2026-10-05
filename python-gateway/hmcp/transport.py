from __future__ import annotations

import asyncio
from abc import ABC, abstractmethod

import serial

from .protocol import HDR, MAGIC, MAX_PAYLOAD, ProtocolError


class Transport(ABC):
  @abstractmethod
  async def open(self) -> None:
    raise NotImplementedError

  @abstractmethod
  async def close(self) -> None:
    raise NotImplementedError

  @abstractmethod
  async def write(self, data: bytes) -> None:
    raise NotImplementedError

  @abstractmethod
  async def read_packet(self) -> bytes:
    raise NotImplementedError


class SerialTransport(Transport):
  def __init__(self, port: str, baud: int = 115200, timeout: float = 1.0):
    self.port = port
    self.baud = baud
    self.timeout = timeout
    self.ser: serial.Serial | None = None
    self.lock = asyncio.Lock()

  async def open(self) -> None:
    if self.ser and self.ser.is_open:
      return
    self.ser = await asyncio.to_thread(serial.Serial, self.port, self.baud, timeout=self.timeout)

  async def close(self) -> None:
    if not self.ser:
      return
    await asyncio.to_thread(self.ser.close)
    self.ser = None

  async def write(self, data: bytes) -> None:
    if not self.ser:
      raise RuntimeError("transport is not open")
    async with self.lock:
      n = await asyncio.to_thread(self.ser.write, data)
      if n != len(data):
        raise IOError("short serial write")
      await asyncio.to_thread(self.ser.flush)

  async def read_packet(self) -> bytes:
    if not self.ser:
      raise RuntimeError("transport is not open")

    while True:
      b = await asyncio.to_thread(self.ser.read, 1)
      if not b:
        raise TimeoutError("serial read timed out")
      if b[0] == MAGIC:
        break

    rest = await asyncio.to_thread(self.ser.read, HDR.size - 1)
    if len(rest) != HDR.size - 1:
      raise TimeoutError("serial header timed out")

    hdr = b + rest
    _, _, _, _, _, ln = HDR.unpack(hdr)
    if ln > MAX_PAYLOAD:
      raise ProtocolError("payload too large")

    tail = await asyncio.to_thread(self.ser.read, ln + 2)
    if len(tail) != ln + 2:
      raise TimeoutError("serial payload timed out")

    return hdr + tail
