# Hardware Model Control Protocol

Hardware Model Control Protocol (HMCP) is a compact binary protocol for controlling MCU hardware I/O and peripherals through a common agent-friendly interface.

The protocol is designed for low-resource microcontrollers where JSON, plain-text command parsing, dynamic allocation, and large runtime dependencies are not desirable.

## Goals

- transport-independent binary framing
- small MCU footprint
- no heap allocation required in the core protocol path
- common commands for GPIO, ADC, PWM, timers, I2C, SPI, UART, CAN, and other peripherals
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
  hmcp/
    catalog/
      sensors/
      displays/
      expanders/
      chips/
      devices/
      actuators/
      storage/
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
        +-- gateway device catalog
        +-- safe device discovery
        +-- known register/command sequences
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
        +-- transport resource conflict checks
        +-- fixed event queue
        +-- GPIO / ADC / PWM / timers / interrupts
        +-- I2C / SPI / UART / ...
```

## Supported devices and descriptors

| Type | Device | Descriptor file | Status |
| --- | --- | --- | --- |
| Chip | ATmega328P | `hmcp-core/src/descriptors/chips/atmega328p.c` | Initial descriptor |
| Chip | ATmega2560 | `hmcp-core/src/descriptors/chips/atmega2560.c` | Initial descriptor |
| Board | Arduino Uno | `hmcp-core/src/descriptors/boards/arduino_uno.c` | Descriptor + PlatformIO reference target |
| Board | Arduino Mega 2560 | `hmcp-core/src/descriptors/boards/arduino_mega2560.c` | Descriptor + multi-UART reference target |

### Arduino Uno descriptor summary

| Resource | Described |
| --- | ---: |
| Exposed pins | 20 |
| ADC channels | 6 |
| PWM channels | 6 |
| I2C buses | 1 |
| SPI buses | 1 |
| UART buses | 1 |

### Arduino Mega 2560 descriptor summary

| Resource | Described |
| --- | ---: |
| Exposed pins | 70 |
| ADC channels | 16 |
| PWM channels | 15 |
| I2C buses | 1 |
| SPI buses | 1 |
| UART buses | 4 |

Physical descriptors and executable capabilities are intentionally separate. A descriptor may report a silicon/board feature even when the current firmware has not registered a HAL for it.

## Peripheral support

| Peripheral | Command space | Descriptor support | Gateway API | Reference execution |
| --- | --- | --- | --- | --- |
| GPIO | `0x0200..0x02FF` | Pin capability flags | Typed tools | ✅ Uno |
| ADC | `0x0300..0x03FF` | ADC channel mapping | `adc_read` | ✅ Uno, 6 channels / 10-bit |
| DAC | `0x0400..0x04FF` | Supported by schema | Capability discovery | ❌ |
| PWM | `0x0500..0x05FF` | PWM pin/channel mapping | `pwm_write` | ✅ Uno |
| Timer | `0x0600..0x06FF` | Generic HAL | `timer_start`, `timer_stop` | ✅ Uno, 4 software timers |
| I2C | `0x0700..0x07FF` | Bus routing + max speed | Typed tools + safe scanner | ✅ Uno up to 400 kHz |
| SPI | `0x0800..0x08FF` | Bus routing + max speed | Typed tools | ✅ Uno up to 8 MHz |
| UART | `0x0900..0x09FF` | Bus routing + max baud | `uart_init`, `uart_write`, `uart_read` | ✅ Mega UART1-UART3; UART0 reserved for HMCP |
| CAN | `0x0A00..0x0AFF` | Bus descriptor type defined | Capability discovery | Planned |
| Interrupt / events | `0x0B00..0x0BFF` | Pin interrupt flags | `gpio_watch`, `gpio_unwatch`, `hmcp_next_event` | ✅ Uno D2/D3 |
| DMA | `0x0C00..0x0CFF` | Capability bit defined | Capability discovery | Planned |
| Memory | `0x0D00..0x0DFF` | Capability bit defined | Raw call available | Planned / privileged |
| Clock | `0x0E00..0x0EFF` | Capability bit defined | Capability discovery | Planned |
| Power | `0x0F00..0x0FFF` | Capability bit defined | Capability discovery | Planned |
| Device-specific | `0x1000..0x1FFF` | Extensible | Raw call available | Platform-defined |

## Transport resource conflicts

HMCP may itself run over UART, USB, I2C, SPI, CAN, BLE, Wi-Fi, Ethernet, or another transport. The core does not assume that the underlying peripheral must always be exclusive.

If a transport implementation cannot safely share its hardware resource, it claims that resource explicitly:

```c
hmcp_hal_claim_resource(
  HMCP_RESOURCE_UART,
  0,
  HMCP_RESOURCE_CLAIM_EXCLUSIVE
);
```

If a transport can safely coexist with normal HAL access, it does not make an exclusive claim.

Current common resource classes include GPIO, ADC, PWM, TIMER, I2C, SPI, UART, CAN, USB, BLE, Wi-Fi, Ethernet, and custom resources. The claim table is fixed-size and heap-free.

When an agent tries to access an exclusively claimed resource, the core returns:

```text
HMCP_ERR_CONFLICT = 0x07
```

This applies consistently across implemented HAL paths. For example, HMCP over an exclusive SPI controller can claim `HMCP_RESOURCE_SPI,0`; generic `SPI_INIT` or `SPI_TRANSFER` commands to bus 0 then fail with `HMCP_ERR_CONFLICT`.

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

## Reactive events

HMCP responses and asynchronous events share the same binary framing. Responses use flag `0x01`; events use flag `0x02` with sequence ID `0`.

Current reactive commands/events:

| Item | ID | Purpose |
| --- | --- | --- |
| `TIMER_START` | `0x0601` | Start one-shot/periodic timer |
| `TIMER_STOP` | `0x0602` | Stop timer |
| `GPIO_WATCH` | `0x0B01` | Subscribe to rising/falling/change edge |
| `GPIO_UNWATCH` | `0x0B02` | Remove GPIO subscription |
| `EVENT_TIMER` | `0x0B80` | Timer expiry notification |
| `EVENT_GPIO_EDGE` | `0x0B81` | GPIO edge notification |

`hmcp-core` contains a fixed, heap-free event queue. ISRs enqueue compact events; firmware sends them later from normal execution context. See `docs/events.md`.

## Gateway device catalog

Device-specific knowledge lives in the Python gateway instead of MCU flash. The MCU only needs generic HMCP operations such as I2C, SPI and GPIO, while gateway drivers provide known register sequences and high-level operations.

Current built-ins:

| Device | Category | Common I2C addresses | Examples |
| --- | --- | --- | --- |
| MPU6050 | Sensor | `0x68`, `0x69` | initialize, identify, read motion |
| SSD1306 | Display | `0x3C`, `0x3D` | initialize, clear, framebuffer, contrast |
| PCF8574 | Expander | `0x20..0x27`, `0x38..0x3F` | port/pin read/write |
| AT24Cxx | EEPROM chip | `0x50..0x57` | paged writes, chunked reads |

Useful MCP tools:

```text
gateway_catalog_list()
gateway_device_call(...)
gateway_i2c_scan(...)
gateway_i2c_identify(...)
```

See `docs/gateway-catalog.md` for driver conventions, safety rules and examples.

## Arduino Uno serial reference

```bash
cd test/arduino-uno
pio run -t upload
python3 smoke.py /dev/tty.usbmodemXXXX
```

UART0 is claimed exclusively because it carries HMCP. The Uno has no spare hardware UART, so the UART HAL is not registered there.

## Arduino Mega 2560 multi-UART reference

```bash
cd test/arduino-mega2560
pio run -t upload
```

UART allocation:

```text
UART0 / Serial  -> HMCP transport, exclusive
UART1 / Serial1 -> available
UART2 / Serial2 -> available
UART3 / Serial3 -> available
```

For the UART1 loopback smoke test, connect Mega TX1 pin 18 to RX1 pin 19 and run:

```bash
python3 -m pip install pyserial
python3 smoke.py /dev/tty.usbmodemXXXX
```

The test confirms that UART0 returns `HMCP_ERR_CONFLICT` while UART1 can initialize, transmit, and receive through HMCP.

## MCP gateway

```bash
cd python-gateway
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

## Current status

Implemented foundations include:

- binary packet framing and CRC16
- request/response sequence correlation
- chip and board descriptors
- pin and bus discovery
- dynamic executable capability advertisement
- HAL execution for GPIO, ADC, PWM, timers, interrupts, I2C, SPI, and UART
- generic heap-free exclusive resource claims for transport conflict protection
- `HMCP_ERR_CONFLICT` for protected resources
- fixed MCU asynchronous event queue
- Arduino Uno reference HAL implementation
- Arduino Mega 2560 multi-UART reference implementation
- serial HMCP transport
- Python HMCP client with event-aware response handling
- MCP gateway with stdio and Streamable HTTP
- typed gateway tools for GPIO, ADC, PWM, timers, events, I2C, SPI, and UART
- gateway-side categorized device catalog
- safe I2C address scanning and confidence-ranked catalog identification
- predefined MPU6050, SSD1306, PCF8574 and AT24Cxx sequences
- raw HMCP calls for development and extensions

Next areas include continuous streaming, more catalog drivers, CAN, richer resource ownership, and batch/local automation execution.

See `docs/` for wire-level, HAL, event, and gateway catalog details.

## License

HMCP is free and open-source software released under the MIT License. See [`LICENSE`](LICENSE).
