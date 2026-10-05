# Arduino Uno

## Descriptor

| Field | Value |
| --- | --- |
| Descriptor symbol | `hmcp_board_arduino_uno` |
| Source | `hmcp-core/src/descriptors/boards/arduino_uno.c` |
| MCU | [ATmega328P](../chips/atmega328p.md) |
| Vendor ID | `0x0001` |
| Family ID | `0x0001` |
| Device ID | `0x0328` |
| Board ID | `0x0001` |
| Reference target | `test/arduino-uno` |

## Descriptor resource summary

| Resource | Described |
| --- | ---: |
| Exposed pins | 20 |
| ADC channels | 6 |
| PWM channels | 6 |
| I2C buses | 1 |
| SPI buses | 1 |
| UART buses | 1 |

## Important pin capabilities

| Pins | Descriptor capabilities |
| --- | --- |
| D0, D1 | GPIO + UART |
| D2 | GPIO + external interrupt |
| D3 | GPIO + PWM + external interrupt |
| D5, D6, D9 | GPIO + PWM |
| D10, D11 | GPIO + PWM + SPI |
| D12, D13 | GPIO + SPI |
| A0-A3 / descriptor pins 14-17 | GPIO + ADC |
| A4 / descriptor pin 18 | GPIO + ADC + I2C |
| A5 / descriptor pin 19 | GPIO + ADC + I2C |

## Bus mappings

| HMCP bus | Max speed | Board pins | Function |
| --- | ---: | --- | --- |
| I2C0 | 400 kHz | A4/D18, A5/D19 | SDA, SCL |
| SPI0 | 8 MHz | D10, D11, D12, D13 | SS, MOSI, MISO, SCK |
| UART0 | 2 Mbaud descriptor limit | D0, D1 | RX, TX |

## Reference execution status

The current PlatformIO reference target registers these HALs:

| HAL | Status | Notes |
| --- | --- | --- |
| GPIO | ✅ | `pinMode`, `digitalWrite`, `digitalRead` |
| ADC | ✅ | A0-A5, 10-bit `analogRead` |
| PWM | ✅ | descriptor-validated PWM pins |
| Timer | ✅ | four software timers using `millis()` |
| Interrupt | ✅ | D2 and D3 external interrupts |
| I2C | ✅ | Arduino `Wire`, up to 400 kHz |
| SPI | ✅ | Arduino `SPI`, up to 8 MHz |
| UART | ❌ | UART0 is consumed by the HMCP transport |

## HMCP transport and resource conflict

The reference firmware runs HMCP over `Serial`, which uses UART0. It therefore claims UART0 exclusively:

```c
hmcp_hal_claim_resource(
  HMCP_RESOURCE_UART,
  0,
  HMCP_RESOURCE_CLAIM_EXCLUSIVE
);
```

Because the Uno has only one hardware UART, there is no spare UART to expose through the general UART HAL in this target.

## Build and test

```bash
cd test/arduino-uno
pio run -t upload
python3 -m pip install pyserial
python3 smoke.py /dev/tty.usbmodemXXXX
```

The smoke test covers GPIO, ADC, PWM, timer events, interrupt subscription, and capability discovery.

## Status notes

This page describes the current HMCP descriptor and reference target, not every capability of the ATmega328P silicon. Physical descriptor support and runtime `GET_CAPS` results are intentionally separate.
