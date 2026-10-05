# Arduino Mega 2560 Multi-UART HMCP Test

This target demonstrates HMCP resource conflict handling on a board with multiple hardware UARTs.

## UART allocation

| HMCP UART bus | Arduino UART | Pins | Status |
| --- | --- | --- | --- |
| 0 | `Serial` | RX0=0, TX0=1 | Reserved exclusively for HMCP transport |
| 1 | `Serial1` | RX1=19, TX1=18 | Available to HMCP UART tools |
| 2 | `Serial2` | RX2=17, TX2=16 | Available to HMCP UART tools |
| 3 | `Serial3` | RX3=15, TX3=14 | Available to HMCP UART tools |

The firmware registers the generic UART HAL, so `HMCP_CAP_UART` is advertised. UART0 remains protected by a generic exclusive resource claim:

```c
hmcp_hal_claim_resource(
  HMCP_RESOURCE_UART,
  0,
  HMCP_RESOURCE_CLAIM_EXCLUSIVE
);
```

Any `UART_INIT`, `UART_WRITE`, or `UART_READ` command targeting bus 0 returns `HMCP_ERR_CONFLICT` (`0x07`). UART1-UART3 continue normally.

## Build and upload

```bash
cd test/arduino-mega2560
pio run -t upload
```

## UART1 loopback test

Wire:

```text
Mega pin 18 (TX1) -> Mega pin 19 (RX1)
```

Install pyserial and run:

```bash
python3 -m pip install pyserial
python3 smoke.py /dev/tty.usbmodemXXXX
```

The smoke test verifies:

1. UART capability is advertised.
2. UART0 returns `HMCP_ERR_CONFLICT` because it carries HMCP.
3. UART1 configures to 115200 8N1.
4. UART1 writes a test frame.
5. The looped-back frame is read through HMCP.

## Transport-independent conflict rule

The reservation mechanism is not UART-specific. An HMCP transport claims a resource only when the underlying peripheral cannot safely be shared. For example:

```c
/* HMCP over an exclusive SPI controller */
hmcp_hal_claim_resource(HMCP_RESOURCE_SPI, 0, HMCP_RESOURCE_CLAIM_EXCLUSIVE);

/* HMCP over an exclusive I2C controller */
hmcp_hal_claim_resource(HMCP_RESOURCE_I2C, 0, HMCP_RESOURCE_CLAIM_EXCLUSIVE);

/* HMCP over CAN where the controller is dedicated to HMCP */
hmcp_hal_claim_resource(HMCP_RESOURCE_CAN, 1, HMCP_RESOURCE_CLAIM_EXCLUSIVE);
```

If a transport can safely share the underlying resource, it should not make an exclusive claim. This keeps conflict policy in the transport/platform integration instead of hard-coding assumptions into HMCP core.
