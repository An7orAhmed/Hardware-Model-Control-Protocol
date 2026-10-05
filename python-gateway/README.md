# HMCP Python Gateway

The Python gateway connects a standard MCP host or agent to a microcontroller running HMCP.

The MCU side stays binary and small. The gateway handles serial communication, request correlation, capability discovery and agent facing MCP tools.

## Install

```bash
cd python-gateway
python3 -m pip install -e .
```

## Local MCP over stdio

```bash
hmcp-gateway \
  --transport stdio \
  --port /dev/tty.usbmodem1101 \
  --baud 115200
```

The MCP host launches this command as a subprocess and communicates over stdin and stdout. The serial port is used only between the gateway and MCU.

## MCP over HTTP

```bash
hmcp-gateway \
  --transport http \
  --port /dev/tty.usbmodem1101 \
  --baud 115200 \
  --host 127.0.0.1 \
  --http-port 8000
```

The MCP endpoint is then:

```text
http://127.0.0.1:8000/mcp
```

The gateway uses MCP Streamable HTTP for network clients.

## Startup flow

```text
MCP host / agent
      |
      | stdio or Streamable HTTP
      v
HMCP Python Gateway
      |
      | opens MCU transport
      v
Serial / future BLE / TCP / other transport
      |
      v
MCU hmcp-core
```

At startup the gateway opens the configured MCU transport and runs:

```text
PING
GET_DEVICE
GET_CAPS
```

The discovered capability bitmap is cached in the HMCP client. Typed tools reject unsupported hardware features before sending a command to the device.

## Current MCP tools

System tools:

```text
hmcp_ping
hmcp_get_device
hmcp_get_capabilities
hmcp_raw_call
```

GPIO tools:

```text
gpio_config
gpio_write
gpio_read
```

I2C tools:

```text
i2c_init
i2c_write
i2c_read
i2c_write_read
```

SPI tools:

```text
spi_init
spi_transfer
```

UART tools:

```text
uart_init
uart_write
uart_read
```

The generic raw command tool remains available for protocol development and device specific extensions.

## Capability semantics

A capability means the device implements that HMCP feature. It does not only mean the MCU contains that hardware peripheral.

For example, an ATmega328P physically has GPIO, ADC, SPI, I2C and UART, but those capability bits must remain disabled until their HMCP handlers exist in the test firmware.

## Planned transports

The gateway transport API is separate from the HMCP client. Serial is implemented first. Future adapters can implement the same interface for TCP, BLE, Bluetooth Classic, USB HID, CAN gateways or other media.
