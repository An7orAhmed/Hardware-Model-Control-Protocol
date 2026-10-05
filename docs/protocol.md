# HMCP Protocol

HMCP uses a transport independent binary request and response protocol.

## Design rules

1. The MCU never needs JSON or text parsing.
2. The same packet format must work over any reliable byte transport.
3. Device discovery is mandatory.
4. Unknown commands and fields must fail safely.
5. Device specific functions live outside the common command range.
6. The protocol must be implementable without heap allocation.

## Message types

The flags field identifies request, response, event and stream packets. Exact bit assignments are still under design.

## Endianness

All multi byte integer values use little endian encoding.
