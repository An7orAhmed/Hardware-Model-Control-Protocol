# Hardware Model Control Protocol

Hardware Model Control Protocol (HMCP) is a compact binary protocol for controlling MCU hardware I/O and peripherals through a common agent friendly interface.

The protocol is designed for low resource microcontrollers where JSON, plain text command parsing, dynamic allocation and large runtime dependencies are not desirable.

## Goals

* transport independent binary framing
* small firmware footprint
* no heap allocation required
* common commands for GPIO, ADC, PWM, I2C, SPI, UART and other peripherals
* chip and capability discovery at runtime
* request, response, event and streaming support
* safe abstraction for agents, test tools and remote hardware control
* host side gateway that can expose the MCU through higher level APIs or MCP tools

## Repository

```text
hmcp-core/
python-gateway/
docs/
test/
README.md
```

## Architecture

```text
AI Agent / Application
        |
        | MCP / API
        v
Python HMCP Gateway
        |
        | HMCP binary frames
        v
UART / USB / I2C / SPI / CAN / BLE / WiFi / other transport
        |
        v
MCU HMCP Engine
        |
        +-- GPIO
        +-- ADC / DAC
        +-- PWM / Timers
        +-- I2C / SPI / UART
        +-- CAN / DMA / storage / device specific hardware
```

The wire format is binary. Hex is only a human readable representation for debugging.

## Current status

The first implementation includes the packet codec, CRC16, request correlation, device discovery commands, common command ID ranges and a Python compatible encoder and decoder.

The reusable MCU protocol library lives in `hmcp-core/`. Board specific firmware and test applications should consume that core rather than treating it as a complete firmware image.

See `docs/` for the protocol design.
