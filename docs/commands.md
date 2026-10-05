# Command Space

HMCP command IDs are grouped by subsystem.

| Range | Group |
| --- | --- |
| `0x0000..0x00FF` | System |
| `0x0100..0x01FF` | Device information |
| `0x0200..0x02FF` | GPIO |
| `0x0300..0x03FF` | ADC |
| `0x0400..0x04FF` | DAC |
| `0x0500..0x05FF` | PWM |
| `0x0600..0x06FF` | Timer |
| `0x0700..0x07FF` | I2C |
| `0x0800..0x08FF` | SPI |
| `0x0900..0x09FF` | UART |
| `0x0A00..0x0AFF` | CAN |
| `0x0B00..0x0BFF` | Interrupts and events |
| `0x0C00..0x0CFF` | DMA |
| `0x0D00..0x0DFF` | Memory |
| `0x0E00..0x0EFF` | Clock |
| `0x0F00..0x0FFF` | Power |
| `0x1000..0x1FFF` | Device specific |

All multibyte numeric fields use little endian encoding.

## System and discovery

| Command | ID | Request | Response body |
| --- | --- | --- | --- |
| `PING` | `0x0001` | empty | empty |
| `GET_DEVICE` | `0x0100` | empty | `vendor:u16 family:u16 device:u16 fw_version:u16` |
| `GET_CAPS` | `0x0101` | empty | `caps:u32` |

Every normal response payload begins with one HMCP status byte. The response body above follows that status byte.

## GPIO

| Command | ID | Request | Response body |
| --- | --- | --- | --- |
| `GPIO_CONFIG` | `0x0201` | `pin:u8 mode:u8 pull:u8` | empty |
| `GPIO_WRITE` | `0x0202` | `pin:u8 value:u8` | empty |
| `GPIO_READ` | `0x0203` | `pin:u8` | `value:u8` |

Suggested GPIO mode values are `0=input`, `1=output`, `2=alternate`, `3=analog`.

Suggested pull values are `0=none`, `1=up`, `2=down`.

## I2C

| Command | ID | Request | Response body |
| --- | --- | --- | --- |
| `I2C_INIT` | `0x0701` | `bus:u8 speed_hz:u32` | empty |
| `I2C_WRITE` | `0x0702` | `bus:u8 address:u16 data:bytes` | empty |
| `I2C_READ` | `0x0703` | `bus:u8 address:u16 length:u16` | read bytes |
| `I2C_WRITE_READ` | `0x0704` | `bus:u8 address:u16 write_len:u16 read_len:u16 write_data:bytes` | read bytes |

The 16 bit address field supports both normal 7 bit addresses and future 10 bit addressing without changing the wire layout.

## SPI

| Command | ID | Request | Response body |
| --- | --- | --- | --- |
| `SPI_INIT` | `0x0801` | `bus:u8 speed_hz:u32 mode:u8 bit_order:u8` | empty |
| `SPI_TRANSFER` | `0x0802` | `bus:u8 length:u16 tx:bytes` | RX bytes |

SPI mode uses values `0..3`. Bit order uses `0=MSB first` and `1=LSB first`.

## UART

| Command | ID | Request | Response body |
| --- | --- | --- | --- |
| `UART_INIT` | `0x0901` | `bus:u8 baud:u32 data_bits:u8 stop_bits:u8 parity:u8` | empty |
| `UART_WRITE` | `0x0902` | `bus:u8 data:bytes` | empty |
| `UART_READ` | `0x0903` | `bus:u8 length:u16` | read bytes |

Parity values use `0=none`, `1=odd`, `2=even`.

## Capability rule

A device should advertise a subsystem capability only when the corresponding HMCP commands are implemented and usable. Silicon presence alone is not enough.
