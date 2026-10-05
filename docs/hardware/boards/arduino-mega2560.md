# Arduino Mega 2560

## Descriptor

| Field | Value |
| --- | --- |
| Descriptor symbol | `hmcp_board_arduino_mega2560` |
| Source | `hmcp-core/src/descriptors/boards/arduino_mega2560.c` |
| MCU | [ATmega2560](../chips/atmega2560.md) |
| Vendor ID | `0x0001` |
| Family ID | `0x0001` |
| Device ID | `0x2560` |
| Board ID | `0x0002` |
| Reference target | `test/arduino-mega2560` |

## Descriptor resource summary

| Resource | Described |
| --- | ---: |
| Exposed pins | 70 |
| ADC channels | 16 |
| PWM channels | 15 |
| I2C buses | 1 |
| SPI buses | 1 |
| UART buses | 4 |

## Important pin capabilities

| Pins | Descriptor capabilities |
| --- | --- |
| D0, D1 | GPIO + UART0 |
| D2, D3 | GPIO + PWM + external interrupt |
| D4-D13 | GPIO + PWM where mapped by descriptor |
| D14-D19 | GPIO + UART3/UART2/UART1 routing; D18/D19 also external interrupt |
| D20, D21 | GPIO + I2C + external interrupt |
| D44-D46 | GPIO + PWM |
| D50-D53 | GPIO + SPI |
| D54-D69 | GPIO + ADC0-ADC15 |

## Bus mappings

| HMCP bus | Max speed | Board pins | Function |
| --- | ---: | --- | --- |
| I2C0 | 400 kHz | D20, D21 | SDA, SCL |
| SPI0 | 8 MHz | D53, D51, D50, D52 | SS, MOSI, MISO, SCK |
| UART0 | 2 Mbaud descriptor limit | D0, D1 | RX0, TX0 |
| UART1 | 2 Mbaud descriptor limit | D19, D18 | RX1, TX1 |
| UART2 | 2 Mbaud descriptor limit | D17, D16 | RX2, TX2 |
| UART3 | 2 Mbaud descriptor limit | D15, D14 | RX3, TX3 |

## Reference execution status

The current `test/arduino-mega2560` target is intentionally focused on multi-UART execution and transport conflict handling.

| HAL | Status | Notes |
| --- | --- | --- |
| GPIO | — | described physically, not registered by this reference target |
| ADC | — | described physically, not registered by this reference target |
| PWM | — | described physically, not registered by this reference target |
| Timer | — | not registered by this reference target |
| Interrupt | — | described physically, not registered by this reference target |
| I2C | — | described physically, not registered by this reference target |
| SPI | — | described physically, not registered by this reference target |
| UART | ✅ | UART1-UART3 exposed; UART0 protected |

`—` means descriptor support exists where applicable, but the current example firmware has not registered that HAL.

## HMCP transport and UART allocation

The reference firmware runs HMCP over `Serial` / UART0 and claims that resource exclusively.

| HMCP UART bus | Arduino UART | Pins | Runtime status |
| --- | --- | --- | --- |
| 0 | `Serial` | RX0=D0, TX0=D1 | HMCP transport; exclusive |
| 1 | `Serial1` | RX1=D19, TX1=D18 | Available to agent UART tools |
| 2 | `Serial2` | RX2=D17, TX2=D16 | Available to agent UART tools |
| 3 | `Serial3` | RX3=D15, TX3=D14 | Available to agent UART tools |

The transport claim is generic:

```c
hmcp_hal_claim_resource(
  HMCP_RESOURCE_UART,
  0,
  HMCP_RESOURCE_CLAIM_EXCLUSIVE
);
```

`UART_INIT`, `UART_WRITE`, and `UART_READ` on bus 0 therefore return `HMCP_ERR_CONFLICT`. UART1-UART3 remain executable.

## Build and UART loopback test

```bash
cd test/arduino-mega2560
pio run -t upload
```

For UART1 loopback, connect:

```text
D18 / TX1 -> D19 / RX1
```

Then run:

```bash
python3 -m pip install pyserial
python3 smoke.py /dev/tty.usbmodemXXXX
```

The smoke test verifies that UART capability is advertised, UART0 is rejected with `HMCP_ERR_CONFLICT`, and UART1 can initialize, transmit, and receive through HMCP.

## Status notes

The board descriptor describes physical topology independently of the example firmware. Future Mega reference targets may register GPIO, ADC, PWM, I2C, SPI, timers, and interrupts without changing this descriptor.
