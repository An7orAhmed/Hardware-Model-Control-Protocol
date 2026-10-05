# Transports

HMCP is transport independent. A transport only needs to carry HMCP frames between the host and MCU.

Planned adapters include UART, USB CDC, USB HID, I2C, SPI, CAN, RS485, Bluetooth Classic, BLE, WiFi TCP, WiFi UDP and Ethernet.

Stream transports need a framing strategy that can recover packet boundaries after dropped or corrupt bytes. Packet oriented transports can carry one or more HMCP frames directly.

The core HMCP parser must not depend on any transport driver.
