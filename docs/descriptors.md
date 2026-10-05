# HMCP Descriptors

Descriptors are part of `hmcp-core` and describe physical chip and board topology independently from executable HMCP capabilities.

## Layout

```text
hmcp-core/
  include/
    hmcp_descriptor.h
  src/
    descriptors/
      hmcp_descriptor.c
      chips/
        atmega328p.c
      boards/
        arduino_uno.c
```

Chip descriptors contain MCU-level information. Board descriptors contain the exposed board pin map, physical pin capabilities, channel mappings, and bus routing.

This separation allows multiple boards using the same MCU to share chip-level information without sharing board-specific wiring.

## Descriptor Commands

### `GET_DESCRIPTOR` `0x0102`

Returns a compact 16-byte summary:

| Offset | Type | Field |
| --- | --- | --- |
| 0 | `u16` | vendor |
| 2 | `u16` | family |
| 4 | `u16` | device |
| 6 | `u16` | board |
| 8 | `u16` | exposed pin count |
| 10 | `u8` | ADC channels |
| 11 | `u8` | PWM channels |
| 12 | `u8` | I2C instances |
| 13 | `u8` | SPI instances |
| 14 | `u8` | UART instances |
| 15 | `u8` | described buses |

### `GET_PIN_INFO` `0x0103`

Request payload: `u16 pin_id`.

Response contains pin ID, physical capability bitmap, ADC channel and PWM channel.

Physical pin capabilities include digital input, digital output, ADC, DAC, PWM, I2C, SPI, UART and interrupt support.

### `GET_BUS_INFO` `0x0104`

Request payload: `u8 bus_type, u8 index`.

Response contains bus type, index, maximum described speed and up to four routed board pin IDs.

Bus types currently include I2C, SPI, UART and CAN.

## Capability vs Descriptor

`GET_CAPS` describes HMCP operations currently implemented by the running firmware.

Descriptors describe physical hardware topology.

A board may physically expose SPI pins in its descriptor while the firmware capability bitmap does not advertise SPI if the SPI HMCP handlers are not implemented. Agents should inspect both before attempting an operation.
