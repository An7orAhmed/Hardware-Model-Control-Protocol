# Capability Discovery

HMCP devices expose hardware support through common discovery commands.

The first version uses a compact capability bitmap for broad feature discovery. Later revisions can expose detailed descriptors for pins, peripheral instances, channels, limits and alternate functions.

Suggested capability bits include GPIO, ADC, DAC, PWM, timers, I2C, SPI, UART, CAN, DMA, USB, storage, RTC, BLE, WiFi and Ethernet.

Detailed discovery should be query based so small MCUs only store descriptors for hardware they actually provide.
