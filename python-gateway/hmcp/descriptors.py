from __future__ import annotations

import struct
from dataclasses import dataclass
from enum import IntEnum, IntFlag


class PinCapability(IntFlag):
  DIGITAL_IN = 1 << 0
  DIGITAL_OUT = 1 << 1
  ADC = 1 << 2
  DAC = 1 << 3
  PWM = 1 << 4
  I2C = 1 << 5
  SPI = 1 << 6
  UART = 1 << 7
  INTERRUPT = 1 << 8


class BusType(IntEnum):
  I2C = 1
  SPI = 2
  UART = 3
  CAN = 4


@dataclass(slots=True)
class DescriptorSummary:
  vendor: int
  family: int
  device: int
  board: int
  pin_count: int
  adc_channels: int
  pwm_channels: int
  i2c_count: int
  spi_count: int
  uart_count: int
  bus_count: int


@dataclass(slots=True)
class PinInfo:
  id: int
  caps: int
  adc_channel: int | None
  pwm_channel: int | None

  @property
  def capabilities(self) -> list[str]:
    return [cap.name.lower() for cap in PinCapability if self.caps & int(cap)]


@dataclass(slots=True)
class BusInfo:
  type: int
  index: int
  max_speed_hz: int
  pins: list[int | None]

  @property
  def type_name(self) -> str:
    try:
      return BusType(self.type).name.lower()
    except ValueError:
      return f"unknown_{self.type}"


def decode_summary(data: bytes) -> DescriptorSummary:
  if len(data) != 16:
    raise ValueError("invalid descriptor summary length")
  vendor, family, device, board, pin_count = struct.unpack_from("<HHHHH", data)
  return DescriptorSummary(
    vendor=vendor,
    family=family,
    device=device,
    board=board,
    pin_count=pin_count,
    adc_channels=data[10],
    pwm_channels=data[11],
    i2c_count=data[12],
    spi_count=data[13],
    uart_count=data[14],
    bus_count=data[15]
  )


def decode_pin(data: bytes) -> PinInfo:
  if len(data) != 8:
    raise ValueError("invalid pin descriptor length")
  pin, caps = struct.unpack_from("<HI", data)
  adc = data[6]
  pwm = data[7]
  return PinInfo(pin, caps, None if adc == 0xFF else adc, None if pwm == 0xFF else pwm)


def decode_bus(data: bytes) -> BusInfo:
  if len(data) != 14:
    raise ValueError("invalid bus descriptor length")
  kind, index, speed, a, b, c, d = struct.unpack("<BBIHHHH", data)
  pins = [None if p == 0xFFFF else p for p in (a, b, c, d)]
  return BusInfo(kind, index, speed, pins)
