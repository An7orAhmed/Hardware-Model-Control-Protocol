# Arduino Uno HMCP Test

This PlatformIO project runs the shared HMCP firmware core on an Arduino Uno and exposes the protocol over USB serial at 115200 baud.

The project consumes `../../firmware` as a local PlatformIO library. This keeps the Uno target independent from the internal source layout and gives future boards the same integration pattern.

## Build

```bash
cd test/arduino-uno
pio run
```

## Upload

```bash
pio run -t upload
```

## Serial test

Install pyserial:

```bash
python3 -m pip install pyserial
```

Then run:

```bash
python3 smoke.py /dev/tty.usbmodemXXXX
```

On Linux the port may look like `/dev/ttyACM0`. On Windows use a COM port such as `COM4`.

The smoke test sends these HMCP commands:

1. PING
2. GET_DEVICE
3. GET_CAPS

The Arduino responds using the same HMCP binary packet format. The first response payload byte is the HMCP status code.

## Reuse for other boards

A new PlatformIO target can use the same firmware core by adding:

```ini
lib_extra_dirs = ../../firmware
```

Then application code only needs:

```cpp
#include <hmcp.h>
```

Board specific GPIO, I2C, SPI, UART, BLE, WiFi and other hardware adapters will live outside the protocol core.
