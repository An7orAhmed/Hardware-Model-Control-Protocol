# HMCP HAL Execution Layer

The HAL execution layer connects protocol commands to platform-specific hardware implementations without making `hmcp-core` depend on Arduino, STM32 HAL, ESP-IDF, Zephyr, vendor SDKs, or an RTOS.

## Design

`hmcp-core` owns command validation, payload decoding, dispatch, response formatting, executable capability tracking, resource conflict checks, and the fixed asynchronous event queue. Board or platform firmware registers callback tables that perform the actual hardware operation.

```text
HMCP request
   |
   v
hmcp_dispatch()
   |
   v
hmcp_hal_dispatch()
   |
   +--> resource conflict check
   +--> GPIO callbacks
   +--> ADC callbacks
   +--> PWM callbacks
   +--> timer callbacks
   +--> interrupt/watch callbacks
   +--> I2C callbacks
   +--> SPI callbacks
   +--> UART callbacks
   +--> future CAN / storage / ... callbacks
```

Descriptors remain separate from HAL execution. A descriptor describes physical hardware and routing; a HAL registration means that feature is actually executable through HMCP.

## Dynamic capabilities

Registering a HAL enables the corresponding `HMCP_CAP_*` bit automatically. Unregistering it removes the bit. This keeps `GET_CAPS` aligned with what the current firmware can actually execute.

| HAL | Capability bit | Arduino Uno | Arduino Mega 2560 |
| --- | --- | --- | --- |
| GPIO | `HMCP_CAP_GPIO` | Yes | Descriptor available |
| ADC | `HMCP_CAP_ADC` | Yes, 6 channels / 10-bit | Descriptor available |
| PWM | `HMCP_CAP_PWM` | Yes | Descriptor available |
| Timer | `HMCP_CAP_TIMER` | Yes, 4 software timers | Not registered in UART reference target |
| Interrupt | `HMCP_CAP_INTERRUPT` | Yes, D2/D3 | Not registered in UART reference target |
| I2C | `HMCP_CAP_I2C` | Yes | Descriptor available |
| SPI | `HMCP_CAP_SPI` | Yes | Descriptor available |
| UART | `HMCP_CAP_UART` | No; UART0 carries HMCP | Yes; UART1-UART3 available |

## Transport resource conflicts

HMCP can run over any transport available on an MCU: UART, USB, I2C, SPI, CAN, BLE, Wi-Fi, Ethernet, or a custom transport. Whether the underlying hardware can be shared is a platform/transport decision, not a protocol assumption.

A transport which needs exclusive ownership claims the resource:

```c
hmcp_hal_claim_resource(
  HMCP_RESOURCE_UART,
  0,
  HMCP_RESOURCE_CLAIM_EXCLUSIVE
);
```

A shareable transport does not make an exclusive claim. The core then allows normal HAL operations on that resource.

Common resource classes are:

```text
GPIO
ADC
PWM
TIMER
I2C
SPI
UART
CAN
USB
BLE
WIFI
ETHERNET
CUSTOM
```

The claim table is fixed-size and heap-free. `HMCP_MAX_RESOURCE_CLAIMS` defaults to 8 and can be overridden at build time.

If a command targets an exclusively claimed resource, `hmcp-core` returns:

```text
HMCP_ERR_CONFLICT = 0x07
```

Examples:

```c
/* HMCP over UART0: UART0 cannot also be reconfigured by an agent. */
hmcp_hal_claim_resource(HMCP_RESOURCE_UART, 0, HMCP_RESOURCE_CLAIM_EXCLUSIVE);

/* HMCP implemented as an exclusive SPI transport. */
hmcp_hal_claim_resource(HMCP_RESOURCE_SPI, 0, HMCP_RESOURCE_CLAIM_EXCLUSIVE);

/* A dedicated CAN controller carrying HMCP. */
hmcp_hal_claim_resource(HMCP_RESOURCE_CAN, 1, HMCP_RESOURCE_CLAIM_EXCLUSIVE);
```

Conflict checks currently protect GPIO, ADC, PWM, timers, I2C, SPI, and UART command paths. Future CAN/USB/network HALs should use the same mechanism.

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

## Timers

```c
hmcp_timer_hal_t timer = {
  .start = timer_start,
  .stop = timer_stop
};
hmcp_hal_register_timer(&timer);
```

| Command | Payload |
| --- | --- |
| `TIMER_START` | `timer_id:u8, period_ms:u32, periodic:u8` |
| `TIMER_STOP` | `timer_id:u8` |

A timer expiry is reported asynchronously as `EVENT_TIMER` with `timer_id:u8, timestamp_ms:u32`.

## GPIO interrupt subscriptions

```c
hmcp_interrupt_hal_t irq = {
  .watch = gpio_watch,
  .unwatch = gpio_unwatch
};
hmcp_hal_register_interrupt(&irq);
```

`GPIO_WATCH` uses `edge=1` rising, `2` falling, or `3` change. GPIO resources claimed exclusively by a transport cannot also be watched or manipulated through HMCP.

## I2C

Commands: `I2C_INIT`, `I2C_WRITE`, `I2C_READ`, `I2C_WRITE_READ`.

If HMCP itself uses an I2C controller in a mode which cannot safely coexist with controller operations, the transport should claim `HMCP_RESOURCE_I2C` for that bus. If the hardware/driver supports safe coexistence, no exclusive claim is required.

## SPI

Commands: `SPI_INIT`, `SPI_TRANSFER`.

The same rule applies to SPI: an HMCP SPI transport claims the controller only when the platform cannot safely share it.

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

The core currently accepts UART reads up to 255 bytes per request. A platform may support only a subset of the valid UART framing combinations and return `HMCP_ERR_UNSUPPORTED` for the rest.

## Arduino Uno reference adapter

The Uno uses UART0 (`Serial`) as the HMCP transport and claims `HMCP_RESOURCE_UART,0` exclusively. It deliberately does not register a UART HAL because there is no spare hardware UART.

Its other reference HALs include GPIO, ADC, PWM, timer, interrupts, I2C, and SPI.

## Arduino Mega 2560 multi-UART reference adapter

`test/arduino-mega2560` demonstrates the same conflict model on a board with four hardware UARTs:

| HMCP bus | Hardware | Pins | Result |
| --- | --- | --- | --- |
| 0 | UART0 / `Serial` | RX0=0, TX0=1 | Exclusive HMCP transport; UART commands return `HMCP_ERR_CONFLICT` |
| 1 | UART1 / `Serial1` | RX1=19, TX1=18 | Available |
| 2 | UART2 / `Serial2` | RX2=17, TX2=16 | Available |
| 3 | UART3 / `Serial3` | RX3=15, TX3=14 | Available |

A loopback smoke test verifies UART0 conflict handling and UART1 TX/RX execution.

## Event queue

`hmcp-core` uses a fixed, heap-free event queue. By default it stores 8 events with up to 16 payload bytes each. See `docs/events.md`.

## Error behavior

- `HMCP_ERR_UNSUPPORTED`: valid feature/option not supported by the platform.
- `HMCP_ERR_INVALID_ARG`: malformed or invalid request.
- `HMCP_ERR_BUSY`: queue/resource capacity exhausted.
- `HMCP_ERR_INTERNAL`: hardware transaction failed unexpectedly.
- `HMCP_ERR_CONFLICT`: requested resource is owned exclusively by the HMCP transport or another subsystem.

## Next HALs

Planned additions include CAN, streaming, storage, higher-resolution timers/counters, and additional transport/reference targets.
