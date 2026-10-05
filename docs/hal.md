# HMCP HAL Execution Layer

The HAL execution layer connects protocol commands to platform-specific hardware implementations without making `hmcp-core` depend on Arduino, STM32 HAL, ESP-IDF, Zephyr, vendor SDKs, or an RTOS.

## Design

`hmcp-core` owns command validation, payload decoding, dispatch, response formatting, executable capability tracking, and the fixed asynchronous event queue. Board or platform firmware registers callback tables that perform the actual hardware operation.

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
   +--> timer callbacks
   +--> interrupt/watch callbacks
   +--> I2C callbacks
   +--> SPI callbacks
   +--> UART callbacks
   +--> future CAN / storage / ... callbacks

hardware ISR / timer
   |
   v
hmcp_event_push()
   |
   v
firmware main loop -> EVENT frame -> gateway
```

Descriptors remain separate from HAL execution. A descriptor describes physical hardware and routing; a HAL registration means that feature is actually executable through HMCP.

## Dynamic capabilities

Registering a HAL enables the corresponding `HMCP_CAP_*` bit automatically. Unregistering it removes the bit. This keeps `GET_CAPS` aligned with what the current firmware can actually execute.

| HAL | Capability bit | Arduino Uno reference adapter |
| --- | --- | --- |
| GPIO | `HMCP_CAP_GPIO` | Yes |
| ADC | `HMCP_CAP_ADC` | Yes, 6 channels / 10-bit |
| PWM | `HMCP_CAP_PWM` | Yes, descriptor-validated PWM pins |
| Timer | `HMCP_CAP_TIMER` | Yes, 4 software timers |
| Interrupt | `HMCP_CAP_INTERRUPT` | Yes, D2/D3 external interrupts |
| I2C | `HMCP_CAP_I2C` | Yes |
| SPI | `HMCP_CAP_SPI` | Yes |
| UART | `HMCP_CAP_UART` | Core HAL implemented; not registered on Uno because UART0 carries HMCP |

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

`PWM_WRITE` request payload is `pin:u8, value:u16, max_value:u16`. The normalized `value/max_value` representation lets each platform scale to its native PWM resolution.

The Arduino Uno adapter validates the requested pin against the board descriptor and scales the value to Arduino's 8-bit `analogWrite()` range.

## Timers

```c
hmcp_timer_hal_t timer = {
  .start = timer_start,
  .stop = timer_stop
};
hmcp_hal_register_timer(&timer);
```

Commands:

| Command | Payload |
| --- | --- |
| `TIMER_START` | `timer_id:u8, period_ms:u32, periodic:u8` |
| `TIMER_STOP` | `timer_id:u8` |

A timer expiry is reported asynchronously as `EVENT_TIMER` with `timer_id:u8, timestamp_ms:u32`.

The Uno reference firmware exposes four non-hard-real-time software timers using `millis()`. They are suitable for agent scheduling and automation but not precise waveform generation.

## GPIO interrupt subscriptions

```c
hmcp_interrupt_hal_t irq = {
  .watch = gpio_watch,
  .unwatch = gpio_unwatch
};
hmcp_hal_register_interrupt(&irq);
```

Commands:

| Command | Payload |
| --- | --- |
| `GPIO_WATCH` | `pin:u8, edge:u8` |
| `GPIO_UNWATCH` | `pin:u8` |

`edge` is `1=rising`, `2=falling`, or `3=change`.

An edge is reported as `EVENT_GPIO_EDGE` with `pin:u8, value:u8, timestamp_ms:u32`.

On Arduino Uno only D2 and D3 expose the external interrupt path used by this reference adapter. The ISR only enqueues an event; the main loop performs HMCP transport output.

## I2C

Commands: `I2C_INIT`, `I2C_WRITE`, `I2C_READ`, `I2C_WRITE_READ`. The Uno adapter supports bus 0, 7-bit addresses, up to 400 kHz, and up to 32-byte Wire transactions.

## SPI

Commands: `SPI_INIT`, `SPI_TRANSFER`. The Uno adapter supports bus 0, modes 0..3, MSB/LSB first, and up to 8 MHz. Chip-select remains GPIO-managed so one SPI bus can serve arbitrary devices.

## UART

The UART HAL is fully implemented in `hmcp-core`. Registering it automatically adds `HMCP_CAP_UART`.

```c
hmcp_uart_hal_t uart = {
  .init = uart_init,
  .write = uart_write,
  .read = uart_read
};
hmcp_hal_register_uart(&uart);
```

Commands:

| Command | Request payload | Response payload |
| --- | --- | --- |
| `UART_INIT` | `bus:u8, baud:u32, data_bits:u8, stop_bits:u8, parity:u8` | empty |
| `UART_WRITE` | `bus:u8, data:bytes` | empty |
| `UART_READ` | `bus:u8, max_len:u16` | up to `max_len` bytes |

UART format values:

| Field | Values |
| --- | --- |
| `data_bits` | `5..9` |
| `stop_bits` | `1` or `2` |
| `parity` | `0=none`, `1=even`, `2=odd` |

`UART_READ` is intentionally bounded by the HMCP packet size. The core currently accepts reads up to 255 bytes in one request. Platforms may return fewer bytes than requested when less data is currently available.

`UART_WRITE` requires the platform HAL to report the number of bytes actually written. A short write is treated as an internal transport failure rather than silently succeeding.

The Python gateway already exposes typed `uart_init`, `uart_write`, and `uart_read` MCP tools. On targets where HMCP itself uses one UART, that bus should not be registered for general UART control unless the transport architecture explicitly supports sharing it.

## Arduino Uno reference adapter

`test/arduino-uno/src/main.cpp` currently maps:

- GPIO -> `pinMode`, `digitalWrite`, `digitalRead`
- ADC -> `analogRead`
- PWM -> `analogWrite`
- Timer -> `millis()`-based scheduler
- GPIO interrupt -> `attachInterrupt` on D2/D3
- I2C -> `Wire`
- SPI -> `SPI`

UART0 is reserved for the HMCP serial transport, so the Uno reference firmware deliberately does not register `hmcp_uart_hal_t` and does not advertise `HMCP_CAP_UART`.

The smoke test validates GPIO, ADC, PWM, capability bits, a one-shot timer event, and interrupt subscribe/unsubscribe commands.

## Event queue

`hmcp-core` uses a fixed, heap-free event queue. By default it stores 8 events with up to 16 payload bytes each. See `docs/events.md` for framing, queue behavior, and gateway handling.

## Error behavior

Platforms should return `HMCP_ERR_UNSUPPORTED` when a valid HMCP option is not supported by that hardware, `HMCP_ERR_INVALID_ARG` for malformed or invalid requests, `HMCP_ERR_BUSY` for queue/resource exhaustion, and `HMCP_ERR_INTERNAL` for failed hardware transactions.

## Next HALs

Planned additions include CAN, streaming, storage, higher-resolution timers/counters, and additional reference targets with multiple hardware UARTs.
