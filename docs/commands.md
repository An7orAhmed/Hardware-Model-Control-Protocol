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

Initial system commands include `PING`, `GET_DEVICE` and `GET_CAPS`.
