# ATmega328P

## Descriptor

| Field | Value |
| --- | --- |
| Descriptor symbol | `hmcp_chip_atmega328p` |
| Source | `hmcp-core/src/descriptors/chips/atmega328p.c` |
| Vendor ID | `0x0001` |
| Family ID | `0x0001` |
| Device ID | `0x0328` |
| Board ID | `0x0000` |
| Status | Initial chip descriptor |

The chip descriptor represents MCU-level resources only. It intentionally does not define a board pin map because package routing and exposed headers are board-specific.

## Resource summary

| Resource | Count |
| --- | ---: |
| ADC channels | 8 |
| PWM channels | 6 |
| I2C controllers | 1 |
| SPI controllers | 1 |
| UART controllers | 1 |

## Pin and bus mapping

The current chip descriptor does not publish pin or bus routing records:

```text
pin_count = 0
bus_count = 0
```

Use a board descriptor for exposed pin mappings and bus routing.

## Known board descriptors

- [Arduino Uno](../boards/arduino-uno.md)

## Notes

Descriptor support does not imply that all listed peripherals are executable in every firmware image. Runtime executable support is reported by `GET_CAPS` and depends on which HALs the board firmware registers.
