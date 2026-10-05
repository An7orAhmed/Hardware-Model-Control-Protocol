# Packet Format

| Field | Size | Description |
| --- | ---: | --- |
| Magic | 1 | `0xA5` |
| Version | 1 | Protocol version |
| Flags | 1 | Message type and options |
| Sequence | 1 | Request and response correlation |
| Command | 2 | Command ID |
| Length | 2 | Payload byte count |
| Payload | N | Command data |
| CRC16 | 2 | CRC16 CCITT over header and payload |

Maximum payload in the reference implementation is currently 256 bytes.
