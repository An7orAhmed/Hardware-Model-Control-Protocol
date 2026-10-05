from hmcp.capabilities import Capability, has, names


def test_capability_names():
  value = int(Capability.GPIO | Capability.I2C | Capability.SPI | Capability.UART)
  assert names(value) == ["gpio", "i2c", "spi", "uart"]


def test_capability_has():
  value = int(Capability.GPIO | Capability.SPI)
  assert has(value, Capability.GPIO)
  assert has(value, Capability.SPI)
  assert not has(value, Capability.I2C)
