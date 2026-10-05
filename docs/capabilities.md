# Capability Discovery

HMCP capability discovery tells an agent what the connected implementation can actually control through HMCP.

A capability bit means the HMCP endpoint implements that feature. It does not only mean the silicon physically contains that peripheral.

## Capability bitmap

| Bit | Name | Meaning |
| --- | --- | --- |
| 0 | GPIO | Digital pin configuration, read and write |
| 1 | ADC | Analog sampling |
| 2 | DAC | Analog output |
| 3 | PWM | PWM output control |
| 4 | TIMER | Timer configuration and control |
| 5 | I2C | I2C controller operations |
| 6 | SPI | SPI controller operations |
| 7 | UART | UART operations |
| 8 | CAN | CAN bus operations |
| 9 | DMA | DMA configuration or streaming support |
| 10 | USB | USB controller functions exposed through HMCP |
| 11 | STORAGE | Flash, EEPROM, SD or other storage operations |
| 12 | RTC | Real time clock operations |
| 13 | BLE | Bluetooth Low Energy controller operations |
| 14 | WIFI | WiFi controller operations |
| 15 | ETHERNET | Ethernet controller operations |
| 16 | INTERRUPT | Event or interrupt subscription support |
| 17 | STREAM | Continuous sample or data streaming |
| 18 | MEMORY | Controlled memory inspection or access |
| 19 | CLOCK | Clock tree inspection or configuration |
| 20 | POWER | Power state and low power controls |
| 21 | DEBUG | Debug and diagnostic operations |
| 22 | FIRMWARE_UPDATE | Firmware update operations |
| 23 | DEVICE_SPECIFIC | Vendor or device extension commands |

Bits 24 through 31 are reserved for future common capabilities.

## Discovery levels

Broad feature discovery uses `GET_CAPS` and returns the 32 bit bitmap above.

The next discovery layer should be query based and describe only resources implemented by the device. Planned descriptor groups include:

* device identity and protocol version
* GPIO pin count and per pin functions
* ADC units, channels, resolution and ranges
* PWM and timer instances and channels
* I2C, SPI and UART instance counts and limits
* alternate pin mappings
* DMA channels
* interrupt and event sources
* memory regions that are safe to expose
* stream limits and supported sample formats
* transport and packet size limits

This keeps small MCU implementations compact while allowing larger devices to expose richer hardware information.

## Agent behavior

The gateway should perform discovery when it connects. Typed MCP tools validate the discovered capability bitmap before sending a hardware command. Unsupported features must fail before a command reaches the device.

A device must not advertise a capability until its HMCP command handlers for that capability are usable.
