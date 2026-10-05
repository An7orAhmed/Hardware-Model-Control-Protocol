# HMCP HAL Execution Layer

The HAL execution layer connects protocol commands to platform-specific hardware implementations without making `hmcp-core` depend on Arduino, STM32 HAL, ESP-IDF, Zephyr, vendor SDKs, or an RTOS.

## Design

`hmcp-core` owns command validation, payload decoding, dispatch, response formatting, and executable capability tracking. Board or platform firmware registers callback tables that perform the actual hardware operation.

```text
HMCP request
   |
   v
hmcp_dispatch()
   |
   v
hmcp_hal_dispatch()
   |
   +--> GPIO callbacks
   +--> I2C callbacks
   +--> SPI callbacks
   +--> future ADC / PWM / UART / CAN / ... callbacks
```

Descriptors remain separate from HAL execution. A descriptor describes physical hardware and routing; a HAL registration means that feature is actually executable through HMCP.

## Dynamic capabilities

Registering a HAL enables the corresponding `HMCP_CAP_*` bit automatically. Unregistering it removes the bit. This keeps `GET_CAPS` aligned with what the current firmware can actually execute.

Currently implemented HAL groups:

| HAL | Capability bit | Arduino Uno reference adapter |
| --- | --- | --- |
| GPIO | `HMCP_CAP_GPIO` | Yes |
| I2C | `HMCP_CAP_I2C` | Yes |
| SPI | `HMCP_CAP_SPI` | Yes |
| UART | `HMCP_CAP_UART` | Not on Uno test because UART0 is the HMCP transport |

## GPIO HAL

```c
hmcp_gpio_hal_t gpio = {
  .config = gpio_config,
  .write = gpio_write,
  .read = gpio_read
};

hmcp_hal_register_gpio(&gpio);
```

| Command | Request payload | Response payload |
| --- | --- | --- |
| `GPIO_CONFIG` | `pin:u8, mode:u8, pull:u8` | empty |
| `GPIO_WRITE` | `pin:u8, value:u8` | empty |
| `GPIO_READ` | `pin:u8` | `value:u8` |

GPIO enums:

| Field | Value | Meaning |
| --- | ---: | --- |
| `mode` | `0` | input |
| `mode` | `1` | output |
| `pull` | `0` | none |
| `pull` | `1` | pull-up |
| `pull` | `2` | pull-down, if supported by platform |

## I2C HAL

```c
hmcp_i2c_hal_t i2c = {
  .init = i2c_init,
  .write = i2c_write,
  .read = i2c_read,
  .write_read = i2c_write_read
};

hmcp_hal_register_i2c(&i2c);
```

| Command | Purpose |
| --- | --- |
| `I2C_INIT` | Initialize a bus and speed |
| `I2C_WRITE` | Write bytes to an address |
| `I2C_READ` | Read bytes from an address |
| `I2C_WRITE_READ` | Combined write + repeated-start read |

The Arduino Uno adapter supports bus `0`, 7-bit addresses, up to 400 kHz, and transactions up to 32 bytes because of the AVR Wire buffer.

## SPI HAL

```c
hmcp_spi_hal_t spi = {
  .init = spi_init,
  .transfer = spi_transfer
};

hmcp_hal_register_spi(&spi);
```

| Command | Purpose |
| --- | --- |
| `SPI_INIT` | Set bus speed, mode, and bit order |
| `SPI_TRANSFER` | Full-duplex transfer |

The Arduino Uno adapter supports bus `0`, modes 0..3, MSB/LSB first, and up to 8 MHz. Chip select is intentionally not embedded in the SPI command; agents or applications can manage CS through GPIO so arbitrary devices and multi-device buses remain possible.

## Arduino Uno reference adapter

`test/arduino-uno/src/main.cpp` is the first reference platform integration. It maps:

- GPIO to `pinMode`, `digitalWrite`, `digitalRead`
- I2C to `Wire`
- SPI to `SPI`

UART0 is reserved for the HMCP serial transport, so `HMCP_CAP_UART` is not registered on this test firmware even though the physical descriptor reports the UART pins.

The smoke test validates GPIO by configuring D13 as output, driving the built-in LED high, reading it, driving it low, and reading it again.

## Error behavior

Platforms should return `HMCP_ERR_UNSUPPORTED` when a valid HMCP option is not supported by that hardware, `HMCP_ERR_INVALID_ARG` for malformed or invalid requests, and `HMCP_ERR_INTERNAL` for failed hardware transactions.

## Planned HALs

The same registration model will be extended to ADC, PWM, UART, timers, interrupts/events, CAN, storage, streaming, and other executable subsystems.
