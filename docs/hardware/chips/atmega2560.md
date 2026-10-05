# ATmega2560

## Descriptor

| Field | Value |
| --- | --- |
| Descriptor symbol | `hmcp_chip_atmega2560` |
| Source | `hmcp-core/src/descriptors/chips/atmega2560.c` |
| Vendor ID | `0x0001` |
| Family ID | `0x0001` |
| Device ID | `0x2560` |
| Board ID | `0x0000` |
| Status | Initial chip descriptor |

The chip descriptor represents MCU-level resources only. It does not define a board pin map; exposed pins and routing belong to board descriptors.

## Resource summary

| Resource | Count |
| --- | ---: |
| ADC channels | 16 |
| PWM channels | 15 |
| I2C controllers | 1 |
| SPI controllers | 1 |
| UART controllers | 4 |

## Pin and bus mapping

The current chip descriptor does not publish package-level pin or bus routing records:

```text
pin_count = 0
bus_count = 0
```

Use a board descriptor for exposed pin mappings and concrete bus routing.

## Known board descriptors

- [Arduino Mega 2560](../boards/arduino-mega2560.md)

## Notes

The four UART controllers make the ATmega2560 useful as the first HMCP multi-UART reference platform. Runtime executable support still depends on the board firmware and resource claims reported by `GET_CAPS` and the HAL layer.
