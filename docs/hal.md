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
   +--> future UART / CAN / storage / ... callbacks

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

## Arduino Uno reference adapter

`test/arduino-uno/src/main.cpp` currently maps:

- GPIO -> `pinMode`, `digitalWrite`, `digitalRead`
- ADC -> `analogRead`
- PWM -> `analogWrite`
- Timer -> `millis()`-based scheduler
- GPIO interrupt -> `attachInterrupt` on D2/D3
- I2C -> `Wire`
- SPI -> `SPI`

UART0 is reserved for the HMCP serial transport.

The smoke test validates GPIO, ADC, PWM, capability bits, a one-shot timer event, and interrupt subscribe/unsubscribe commands.

## Event queue

`hmcp-core` uses a fixed, heap-free event queue. By default it stores 8 events with up to 16 payload bytes each. See `docs/events.md` for framing, queue behavior, and gateway handling.

## Error behavior

Platforms should return `HMCP_ERR_UNSUPPORTED` when a valid HMCP option is not supported by that hardware, `HMCP_ERR_INVALID_ARG` for malformed or invalid requests, `HMCP_ERR_BUSY` for queue/resource exhaustion, and `HMCP_ERR_INTERNAL` for failed hardware transactions.

## Next HALs

Planned additions include UART on boards with a spare UART, CAN, streaming, storage, higher-resolution timers/counters, and other executable subsystems.
