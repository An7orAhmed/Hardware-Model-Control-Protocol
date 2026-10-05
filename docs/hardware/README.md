# Hardware Support and Descriptors

This directory is the source of truth for HMCP chip and board descriptor support.

Hardware support is intentionally split into two layers:

- **descriptor support** describes physical resources, pins, buses, routing, and limits;
- **reference execution support** describes which HMCP HALs are actually registered by a reference firmware target.

A board may therefore describe a peripheral even when the current reference firmware does not expose that peripheral for execution.

## Supported chip descriptors

| Chip | HMCP descriptor | Descriptor source | Hardware document | Status |
| --- | --- | --- | --- | --- |
| ATmega328P | `hmcp_chip_atmega328p` | `hmcp-core/src/descriptors/chips/atmega328p.c` | [ATmega328P](chips/atmega328p.md) | Initial descriptor |
| ATmega2560 | `hmcp_chip_atmega2560` | `hmcp-core/src/descriptors/chips/atmega2560.c` | [ATmega2560](chips/atmega2560.md) | Initial descriptor |

## Supported board descriptors

| Board | MCU | HMCP descriptor | Descriptor source | Hardware document | Reference target |
| --- | --- | --- | --- | --- | --- |
| Arduino Uno | ATmega328P | `hmcp_board_arduino_uno` | `hmcp-core/src/descriptors/boards/arduino_uno.c` | [Arduino Uno](boards/arduino-uno.md) | `test/arduino-uno` |
| Arduino Mega 2560 | ATmega2560 | `hmcp_board_arduino_mega2560` | `hmcp-core/src/descriptors/boards/arduino_mega2560.c` | [Arduino Mega 2560](boards/arduino-mega2560.md) | `test/arduino-mega2560` |

## Reference execution matrix

This table describes the current example firmware targets, not the physical capabilities of the boards.

| Board target | GPIO | ADC | PWM | Timer | Interrupt | I2C | SPI | UART |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Arduino Uno | ✅ | ✅ | ✅ | ✅ | ✅ D2/D3 | ✅ | ✅ | ❌ UART0 carries HMCP |
| Arduino Mega 2560 | — | — | — | — | — | — | — | ✅ UART1-UART3; UART0 carries HMCP |

`—` means the board descriptor may describe that hardware, but the current reference target has not registered that HAL.

## Descriptor rules

Every supported chip or board should have exactly one Markdown file in this directory tree:

```text
docs/hardware/
  README.md
  chips/
    <chip>.md
  boards/
    <board>.md
```

Each hardware page should include:

1. descriptor symbol and C source path;
2. HMCP vendor/family/device/board identifiers;
3. resource counts;
4. bus and important pin mappings where applicable;
5. descriptor status;
6. reference HAL execution status, if a target exists;
7. HMCP transport resource claims/conflicts, if applicable;
8. test target and validation notes.

When adding a new descriptor, update this index and add the corresponding chip/board page instead of expanding the root `README.md`.

## Physical descriptor vs executable capability

`GET_DESCRIPTOR`, `GET_PIN_INFO`, and `GET_BUS_INFO` describe hardware topology. `GET_CAPS` reports what the running firmware can execute now.

For example, the Arduino Uno descriptor reports one UART, but the serial reference firmware uses that UART as the HMCP transport and does not expose it as a general UART HAL. Conversely, the Arduino Mega 2560 describes four UARTs and its current reference target exposes UART1-UART3 while protecting UART0 with an exclusive transport resource claim.
