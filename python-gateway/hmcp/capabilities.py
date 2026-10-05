from enum import IntFlag


class Capability(IntFlag):
  GPIO = 1 << 0
  ADC = 1 << 1
  DAC = 1 << 2
  PWM = 1 << 3
  TIMER = 1 << 4
  I2C = 1 << 5
  SPI = 1 << 6
  UART = 1 << 7
  CAN = 1 << 8
  DMA = 1 << 9
  USB = 1 << 10
  STORAGE = 1 << 11
  RTC = 1 << 12
  BLE = 1 << 13
  WIFI = 1 << 14
  ETHERNET = 1 << 15
  INTERRUPT = 1 << 16
  STREAM = 1 << 17
  MEMORY = 1 << 18
  CLOCK = 1 << 19
  POWER = 1 << 20
  DEBUG = 1 << 21
  FIRMWARE_UPDATE = 1 << 22
  DEVICE_SPECIFIC = 1 << 23


def names(value: int) -> list[str]:
  caps = Capability(value)
  return [cap.name.lower() for cap in Capability if cap in caps]


def has(value: int, cap: Capability) -> bool:
  return bool(Capability(value) & cap)
