# Architecture

HMCP separates agent facing interfaces from the MCU wire protocol.

```text
Agent / application
      |
      | MCP / API / SDK
      v
Host gateway
      |
      | HMCP binary protocol
      v
Transport adapter
      |
      v
MCU HMCP engine
      |
      +-- parser
      +-- dispatcher
      +-- capability database
      +-- resource manager
      +-- permission policy
      +-- peripheral adapters
```

## Firmware layers

The protocol core handles framing, validation, CRC, command dispatch and responses. Hardware specific ports implement GPIO, ADC, PWM, I2C, SPI, UART and other peripheral operations. Transport modules only move bytes.

## Host gateway

The Python gateway converts higher level calls into HMCP packets and translates device descriptors back into agent friendly data. This keeps JSON and MCP level structures away from constrained MCU firmware.

## Future areas

The design should add asynchronous events, streaming, resource ownership, pin conflict detection, privilege levels, firmware update support and richer chip descriptors without breaking the base packet format.
