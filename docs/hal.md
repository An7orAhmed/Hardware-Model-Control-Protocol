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
   +--> registered GPIO callbacks
   +--> future ADC callbacks
   +--> future PWM callbacks
   +--> future I2C callbacks
   +--> future SPI callbacks
   +--> future UART callbacks
```

Descriptors remain separate from HAL execution. A descriptor describes physical hardware and routing; a HAL registration means that feature is actually executable through HMCP.

## Dynamic capabilities

Registering a HAL enables the corresponding `HMCP_CAP_*` bit automatically. Unregistering it removes the bit. This keeps `GET_CAPS` aligned with what the current firmware can actually execute.

The first implemented HAL is GPIO.

## GPIO HAL

Include:

```c
#include "hmcp_hal.h"
```

Register callbacks:

```c
static hmcp_status_t gpio_config(uint16_t pin, uint8_t mode, uint8_t pull) {
  /* platform-specific implementation */
  return HMCP_OK;
}

static hmcp_status_t gpio_write(uint16_t pin, uint8_t value) {
  /* platform-specific implementation */
  return HMCP_OK;
}

static hmcp_status_t gpio_read(uint16_t pin, uint8_t *value) {
  /* platform-specific implementation */
  *value = 0;
  return HMCP_OK;
}

hmcp_gpio_hal_t gpio = {
  .config = gpio_config,
  .write = gpio_write,
  .read = gpio_read
};

hmcp_hal_register_gpio(&gpio);
```

After registration, `GET_CAPS` includes `HMCP_CAP_GPIO`, and the following commands are executable:

| Command | Request payload | Response payload |
| --- | --- | --- |
| `GPIO_CONFIG` | `pin:u8, mode:u8, pull:u8` | empty |
| `GPIO_WRITE` | `pin:u8, value:u8` | empty |
| `GPIO_READ` | `pin:u8` | `value:u8` |

Current GPIO enums:

| Field | Value | Meaning |
| --- | ---: | --- |
| `mode` | `0` | input |
| `mode` | `1` | output |
| `pull` | `0` | none |
| `pull` | `1` | pull-up |
| `pull` | `2` | pull-down, if supported by platform |

Platforms should return `HMCP_ERR_UNSUPPORTED` when a valid HMCP option is not supported by that hardware, and `HMCP_ERR_INVALID_ARG` for malformed or invalid requests.

## Arduino Uno reference adapter

`test/arduino-uno/src/main.cpp` contains the first reference HAL adapter. It maps HMCP GPIO operations to Arduino `pinMode`, `digitalWrite`, and `digitalRead`.

The Uno does not provide a normal internal pull-down through the Arduino API, so `pull=2` returns `HMCP_ERR_UNSUPPORTED`.

The smoke test configures D13 as output, drives the built-in LED high, reads it, drives it low, and reads it again.

## Planned HALs

The same registration model will be extended to ADC, PWM, I2C, SPI, UART, timers, interrupts/events, CAN, storage, and other executable subsystems.
