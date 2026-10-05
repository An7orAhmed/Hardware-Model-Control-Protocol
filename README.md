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

`hmcp-core` is a reusable protocol library, not a complete firmware image. Board firmware should link the core, register a descriptor, and provide platform-specific peripheral handlers.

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
        +-- GPIO / ADC / DAC
        +-- PWM / timers
        +-- I2C / SPI / UART
        +-- CAN / DMA / storage / device-specific hardware
```

The wire format is binary. Hex is only used as a human-readable representation for debugging and gateway tools.

## Supported devices and descriptors

Descriptors are stored inside `hmcp-core/src/descriptors/` so chip-level information and board-level routing stay separate.

| Type | Device | Descriptor file | Status |
| --- | --- | --- | --- |
| Chip | ATmega328P | `hmcp-core/src/descriptors/chips/atmega328p.c` | Initial descriptor |
| Board | Arduino Uno | `hmcp-core/src/descriptors/boards/arduino_uno.c` | Initial descriptor + PlatformIO test |

### Arduino Uno descriptor summary

| Resource | Described |
| --- | ---: |
| Exposed pins | 20 |
| ADC channels | 6 |
| PWM channels | 6 |
| I2C buses | 1 |
| SPI buses | 1 |
| UART buses | 1 |

The descriptor represents physical board capabilities and routing. It does not automatically mean every peripheral has an executable HMCP driver registered.

## Peripheral support

| Peripheral | Command space | Descriptor support | Gateway API | MCU execution status |
| --- | --- | --- | --- | --- |
| GPIO | `0x0200..0x02FF` | Pin capability flags | Typed tools | Planned HAL handler |
| ADC | `0x0300..0x03FF` | ADC channel mapping | Capability discovery | Planned |
| DAC | `0x0400..0x04FF` | Supported by schema | Capability discovery | Planned |
| PWM | `0x0500..0x05FF` | PWM channel mapping | Capability discovery | Planned |
| Timer | `0x0600..0x06FF` | Supported by schema | Capability discovery | Planned |
| I2C | `0x0700..0x07FF` | Bus routing + max speed | Typed tools | Planned HAL handler |
| SPI | `0x0800..0x08FF` | Bus routing + max speed | Typed tools | Planned HAL handler |
| UART | `0x0900..0x09FF` | Bus routing + max baud | Typed tools | Planned HAL handler |
| CAN | `0x0A00..0x0AFF` | Bus descriptor type defined | Capability discovery | Planned |
| Interrupt / events | `0x0B00..0x0BFF` | Pin interrupt flags | Future event tools | Planned |
| DMA | `0x0C00..0x0CFF` | Capability bit defined | Capability discovery | Planned |
| Memory | `0x0D00..0x0DFF` | Capability bit defined | Raw call available | Planned / privileged |
| Clock | `0x0E00..0x0EFF` | Capability bit defined | Capability discovery | Planned |
| Power | `0x0F00..0x0FFF` | Capability bit defined | Capability discovery | Planned |
| Device-specific | `0x1000..0x1FFF` | Extensible | Raw call available | Platform-defined |

## HMCP capability bitmap

A capability bit means that the connected device can execute that HMCP feature. Physical silicon features may still appear in descriptors even when the executable capability bit is not enabled yet.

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

The current descriptor layer provides compact binary discovery commands that the Python gateway converts into agent-friendly objects.

| Command | Purpose |
| --- | --- |
| `GET_DEVICE` | Device identity and firmware version |
| `GET_CAPS` | Executable HMCP capability bitmap |
| `GET_DESCRIPTOR` | Board/device resource summary |
| `GET_PIN_INFO` | Pin capabilities and ADC/PWM channel mapping |
| `GET_BUS_INFO` | I2C/SPI/UART/CAN routing and speed information |

## Example: Arduino Uno over serial

The repository includes a PlatformIO test project at `test/arduino-uno`.

Build and flash:

```bash
cd test/arduino-uno
pio run -t upload
```

Install and run the gateway:

```bash
cd ../../python-gateway
python3 -m pip install -e .

hmcp-gateway \
  --transport stdio \
  --port /dev/tty.usbmodem1101 \
  --baud 115200
```

For a network-accessible MCP endpoint:

```bash
hmcp-gateway \
  --transport http \
  --port /dev/tty.usbmodem1101 \
  --baud 115200 \
  --host 127.0.0.1 \
  --http-port 8000
```

The MCP endpoint is then available at:

```text
http://127.0.0.1:8000/mcp
```

An agent can first inspect the board before taking actions, for example:

```text
1. hmcp_get_device()
2. hmcp_get_capabilities()
3. hmcp_get_descriptor()
4. hmcp_list_pins()
5. hmcp_get_pin_info(pin=11)
6. hmcp_get_bus_info(type="spi", index=0)
```

A typical agent request could be:

```text
Inspect the connected board, find a PWM-capable output pin, and tell me which pin you would use.
```

The agent can use the descriptor data to choose a physically valid pin without hard-coding Arduino Uno knowledge.

## Current status

Implemented foundations include:

- binary packet framing and CRC16
- request/response sequence correlation
- device and capability discovery
- chip and board descriptor architecture
- Arduino Uno / ATmega328P descriptors
- pin and bus discovery
- Python packet encoder/decoder
- serial HMCP transport
- HMCP client abstraction
- MCP gateway with stdio and Streamable HTTP entry points
- typed gateway APIs for GPIO, I2C, SPI, and UART
- raw HMCP command access for development and extensions

The next major layer is platform HAL registration so executable GPIO, ADC, PWM, I2C, SPI, UART, and other peripheral handlers can be plugged into `hmcp-core` without making the protocol engine board-specific.

See `docs/` for the protocol design and wire-level details.

## License

HMCP is free and open-source software released under the MIT License. See [`LICENSE`](LICENSE).
