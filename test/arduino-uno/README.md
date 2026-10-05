# Arduino Uno HMCP Test

This PlatformIO project runs the HMCP firmware core on an Arduino Uno and exposes the protocol over the USB serial port at 115200 baud.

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
