# Hardware Model Control Protocol

Hardware Model Control Protocol (HMCP) is a compact binary protocol for controlling MCU hardware I/O and peripherals through a common agent-friendly interface.

The protocol is designed for low-resource microcontrollers where JSON, plain-text command parsing, dynamic allocation, and large runtime dependencies are not desirable.

## Goals

- transport-independent binary framing
- small MCU footprint
- no heap allocation required in the core protocol path
- common commands for GPIO, ADC, PWM, I2C, SPI, UART, CAN, and other peripherals
- chip, board, pin, bus, and capability discovery at runtime
- request, response, event, and streaming support
- safe abstraction for agents, test tools, remote labs, and hardware automation
- host-side gateway that exposes HMCP devices through standard MCP tools

## Repository

```text
hmcp-core/
  include/
  src/
    descriptors/
      chips/
      boards/
python-gateway/
docs/
test/
LICENSE
README.md
```

`hmcp-core` is a reusable protocol library, not a complete firmware image. Board firmware links the core, registers a descriptor, and registers platform HAL implementations for executable peripherals.

## Architecture

```text
AI Agent / Application
        |
        | Standard MCP
        v
Python HMCP Gateway
        |
        | HMCP binary frames
        v
UART / USB / I2C / SPI / CAN / BLE / WiFi / other transport
        |
        v
MCU + hmcp-core
        |
        +-- descriptor layer
        +-- HAL execution layer
        +-- GPIO / ADC / PWM
        +-- I2C / SPI / UART / ...
```

## Supported devices and descriptors

| Type | Device | Descriptor file | Status |
| --- | --- | --- | --- |
| Chip | ATmega328P | `hmcp-core/src/descriptors/chips/atmega328p.c` | Initial descriptor |
| Board | Arduino Uno | `hmcp-core/src/descriptors/boards/arduino_uno.c` | Descriptor + PlatformIO reference target |

### Arduino Uno descriptor summary

| Resource | Described |
| --- | ---: |
| Exposed pins | 20 |
| ADC channels | 6 |
| PWM channels | 6 |
| I2C buses | 1 |
| SPI buses | 1 |
| UART buses | 1 |

Physical descriptors and executable capabilities are intentionally separate. A descriptor may report a silicon/board feature even when the current firmware has not registered a HAL for it.

## Peripheral support

| Peripheral | Command space | Descriptor support | Gateway API | Arduino Uno execution |
| --- | --- | --- | --- | --- |
| GPIO | `0x0200..0x02FF` | Pin capability flags | Typed tools | ✅ |
| ADC | `0x0300..0x03FF` | ADC channel mapping | `adc_read` | ✅ 6 channels, 10-bit |
| DAC | `0x0400..0x04FF` | Supported by schema | Capability discovery | ❌ |
| PWM | `0x0500..0x05FF` | PWM pin/channel mapping | `pwm_write` | ✅ normalized to 8-bit Arduino PWM |
| Timer | `0x0600..0x06FF` | Supported by schema | Capability discovery | Planned |
| I2C | `0x0700..0x07FF` | Bus routing + max speed | Typed tools | ✅ up to 400 kHz |
| SPI | `0x0800..0x08FF` | Bus routing + max speed | Typed tools | ✅ up to 8 MHz |
| UART | `0x0900..0x09FF` | Bus routing + max baud | Typed tools | Descriptor only; UART0 is HMCP transport |
| CAN | `0x0A00..0x0AFF` | Bus descriptor type defined | Capability discovery | Planned |
| Interrupt / events | `0x0B00..0x0BFF` | Pin interrupt flags | Future event tools | Planned |
| DMA | `0x0C00..0x0CFF` | Capability bit defined | Capability discovery | Planned |
| Memory | `0x0D00..0x0DFF` | Capability bit defined | Raw call available | Planned / privileged |
| Clock | `0x0E00..0x0EFF` | Capability bit defined | Capability discovery | Planned |
| Power | `0x0F00..0x0FFF` | Capability bit defined | Capability discovery | Planned |
| Device-specific | `0x1000..0x1FFF` | Extensible | Raw call available | Platform-defined |

## HMCP capability bitmap

A capability bit means the connected firmware can execute that HMCP feature now.

| Bit | Capability | Purpose |
| ---: | --- | --- |
| 0 | `GPIO` | Digital input/output control |
| 1 | `ADC` | Analog-to-digital conversion |
| 2 | `DAC` | Digital-to-analog conversion |
| 3 | `PWM` | PWM output |
| 4 | `TIMER` | Timer/counter control |
| 5 | `I2C` | I2C controller operations |
| 6 | `SPI` | SPI transfers |
| 7 | `UART` | UART configuration and I/O |
| 8 | `CAN` | CAN operations |
| 9 | `DMA` | DMA control |
| 10 | `USB` | USB-specific control |
| 11 | `STORAGE` | Flash / EEPROM / storage operations |
| 12 | `RTC` | Real-time clock |
| 13 | `BLE` | Bluetooth Low Energy transport/features |
| 14 | `WIFI` | Wi-Fi transport/features |
| 15 | `ETHERNET` | Ethernet transport/features |
| 16 | `INTERRUPT` | Interrupt/event subscriptions |
| 17 | `STREAM` | Continuous sampled data streams |
| 18 | `MEMORY` | Memory/register access |
| 19 | `CLOCK` | Clock-tree control and inspection |
| 20 | `POWER` | Power-management control |
| 21 | `DEBUG` | Debug-specific operations |
| 22 | `FIRMWARE_UPDATE` | Firmware update operations |
| 23 | `DEVICE_SPECIFIC` | Vendor/platform extension commands |

## Descriptor commands

| Command | Purpose |
| --- | --- |
| `GET_DEVICE` | Device identity and firmware version |
| `GET_CAPS` | Executable HMCP capability bitmap |
| `GET_DESCRIPTOR` | Board/device resource summary |
| `GET_PIN_INFO` | Pin capabilities and ADC/PWM mappings |
| `GET_BUS_INFO` | I2C/SPI/UART/CAN routing and speed information |

## Example: Arduino Uno over serial

Build and flash:

```bash
cd test/arduino-uno
pio run -t upload
```

Run the hardware smoke test:

```bash
python3 -m pip install pyserial
python3 smoke.py /dev/tty.usbmodemXXXX
```

The smoke test verifies GPIO, ADC, and PWM execution. It reads A0 and drives PWM on D9 before disabling it.

Install and run the MCP gateway:

```bash
cd ../../python-gateway
python3 -m pip install -e .

hmcp-gateway \
  --transport stdio \
  --port /dev/tty.usbmodem1101 \
  --baud 115200
```

For network agents:

```bash
hmcp-gateway \
  --transport http \
  --port /dev/tty.usbmodem1101 \
  --baud 115200 \
  --host 127.0.0.1 \
  --http-port 8000
```

MCP endpoint:

```text
http://127.0.0.1:8000/mcp
```

Example agent workflow:

```text
1. hmcp_get_device()
2. hmcp_get_capabilities()
3. hmcp_get_descriptor()
4. hmcp_list_pins()
5. adc_read(channel=0)
6. hmcp_get_pin_info(pin=9)
7. pwm_write(pin=9, value=128, max_value=255)
```

Example natural-language task:

```text
Inspect the connected board, read analog channel A0, choose a valid PWM pin, and set it to approximately 50% duty cycle.
```

The agent can derive valid pins and resources from descriptor data instead of hard-coding Arduino Uno knowledge.

## Current status

Implemented foundations include:

- binary packet framing and CRC16
- request/response sequence correlation
- chip and board descriptors
- pin and bus discovery
- dynamic executable capability advertisement
- HAL execution for GPIO, ADC, PWM, I2C, and SPI
- Arduino Uno reference HAL implementation
- serial HMCP transport
- Python HMCP client
- MCP gateway with stdio and Streamable HTTP
- typed gateway tools for GPIO, ADC, PWM, I2C, SPI, and UART
- raw HMCP calls for development and extensions

Next areas include timers, interrupt/event subscriptions, streaming, spare-UART targets, CAN, and resource ownership/conflict management.

See `docs/` for wire-level and HAL details.

## License

HMCP is free and open-source software released under the MIT License. See [`LICENSE`](LICENSE).
