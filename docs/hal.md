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
   +--> ADC callbacks
   +--> PWM callbacks
   +--> I2C callbacks
   +--> SPI callbacks
   +--> future UART / CAN / timer / event callbacks
```

Descriptors remain separate from HAL execution. A descriptor describes physical hardware and routing; a HAL registration means that feature is actually executable through HMCP.

## Dynamic capabilities

Registering a HAL enables the corresponding `HMCP_CAP_*` bit automatically. Unregistering it removes the bit. This keeps `GET_CAPS` aligned with what the current firmware can actually execute.

| HAL | Capability bit | Arduino Uno reference adapter |
| --- | --- | --- |
| GPIO | `HMCP_CAP_GPIO` | Yes |
| ADC | `HMCP_CAP_ADC` | Yes, 6 channels / 10-bit |
| PWM | `HMCP_CAP_PWM` | Yes, descriptor-validated PWM pins |
| I2C | `HMCP_CAP_I2C` | Yes |
| SPI | `HMCP_CAP_SPI` | Yes |
| UART | `HMCP_CAP_UART` | No; UART0 is the HMCP transport |

## GPIO

Commands: `GPIO_CONFIG`, `GPIO_WRITE`, `GPIO_READ`.

## ADC

```c
hmcp_adc_hal_t adc = { .read = adc_read };
hmcp_hal_register_adc(&adc);
```

`ADC_READ` request payload is `channel:u8`. The response payload is the raw conversion result as little-endian `u16`.

The Arduino Uno adapter exposes channels `0..5`, mapped to A0..A5, using the ATmega328P 10-bit ADC. Returned values are therefore `0..1023`.

## PWM

```c
hmcp_pwm_hal_t pwm = { .write = pwm_write };
hmcp_hal_register_pwm(&pwm);
```

`PWM_WRITE` request payload is:

```text
pin:u8, value:u16, max_value:u16
```

This normalized representation avoids forcing every MCU to expose the same native PWM resolution. The target HAL scales `value/max_value` to its native implementation.

The Arduino Uno adapter validates the requested pin against the board descriptor and scales the value to Arduino's 8-bit `analogWrite()` range. For example `value=128, max_value=255` is approximately 50% duty cycle.

## I2C

Commands: `I2C_INIT`, `I2C_WRITE`, `I2C_READ`, `I2C_WRITE_READ`. The Uno adapter supports bus 0, 7-bit addresses, up to 400 kHz, and up to 32-byte Wire transactions.

## SPI

Commands: `SPI_INIT`, `SPI_TRANSFER`. The Uno adapter supports bus 0, modes 0..3, MSB/LSB first, and up to 8 MHz. Chip-select remains GPIO-managed so one SPI bus can serve arbitrary devices.

## Arduino Uno reference adapter

`test/arduino-uno/src/main.cpp` currently maps:

- GPIO -> `pinMode`, `digitalWrite`, `digitalRead`
- ADC -> `analogRead`
- PWM -> `analogWrite`
- I2C -> `Wire`
- SPI -> `SPI`

UART0 is reserved for the HMCP serial transport.

The smoke test validates GPIO, confirms ADC/PWM capability bits, reads A0, writes approximately 50% PWM to D9, then disables PWM output.

## Error behavior

Platforms should return `HMCP_ERR_UNSUPPORTED` when a valid HMCP option is not supported by that hardware, `HMCP_ERR_INVALID_ARG` for malformed or invalid requests, and `HMCP_ERR_INTERNAL` for failed hardware transactions.

## Next HALs

Planned additions include UART on boards with a spare UART, timers, interrupt/event subscriptions, CAN, streaming, storage, and other executable subsystems.
