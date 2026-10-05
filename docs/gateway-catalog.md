# Gateway Device Catalog

The gateway device catalog keeps common sensor, display, memory, expander and actuator sequences on the host instead of consuming MCU flash.

The MCU only needs generic HMCP primitives such as GPIO, ADC, PWM, I2C, SPI and UART. The Python gateway combines those primitives into known device protocols.

```text
python-gateway/hmcp/catalog/
  base.py
  registry.py
  manager.py
  sensors/
    mpu6050.py
  displays/
    ssd1306.py
  expanders/
    pcf8574.py
  chips/
    at24cxx.py
  devices/
  actuators/
  storage/
```

## Why this belongs in the gateway

A small MCU should not need to embed drivers for thousands of possible peripherals. HMCP provides a small set of reusable bus operations. The gateway contains the larger knowledge base: register maps, initialization sequences, scaling rules, page boundaries, display framing and common device workflows.

This means the same MCU firmware can work with new catalog devices without reflashing, as long as the required generic HMCP peripheral capability already exists.

## Built-in catalog entries

| Key | Category | Interface | High-level operations |
| --- | --- | --- | --- |
| `mpu6050` | sensors | I2C | `initialize`, `who_am_i`, `read_motion` |
| `ssd1306` | displays | I2C | `initialize`, `set_contrast`, `invert`, `write_framebuffer`, `clear` |
| `pcf8574` | expanders | I2C | `write_port`, `read_port`, `write_pin` |
| `at24cxx` | chips | I2C | `read_bytes`, `write_bytes` |

## MCP tools

`gateway_catalog_list()` returns all catalog entries, their category, default address, interfaces and whitelisted operations.

`gateway_device_call(device, operation, config_json, args_json)` executes a known high-level sequence.

Example MPU6050:

```text
gateway_device_call(
  device="mpu6050",
  operation="initialize",
  config_json='{"bus":0,"address":104,"speed_hz":400000}',
  args_json='{}'
)
```

Then:

```text
gateway_device_call(
  device="mpu6050",
  operation="read_motion",
  config_json='{"bus":0,"address":104}',
  args_json='{}'
)
```

Example PCF8574:

```text
gateway_device_call(
  device="pcf8574",
  operation="write_port",
  config_json='{"bus":0,"address":32}',
  args_json='{"value":254}'
)
```

Example EEPROM write/read:

```text
gateway_device_call(
  device="at24cxx",
  operation="write_bytes",
  config_json='{"bus":0,"address":80,"address_bytes":2,"page_size":32}',
  args_json='{"offset":256,"data_hex":"48656C6C6F"}'
)
```

```text
gateway_device_call(
  device="at24cxx",
  operation="read_bytes",
  config_json='{"bus":0,"address":80,"address_bytes":2,"page_size":32}',
  args_json='{"offset":256,"length":5}'
)
```

For byte arguments, fields ending in `_hex` are converted to bytes before calling the driver. Byte results are returned as uppercase hexadecimal with a length field.

## Design rules for new catalog drivers

1. Keep MCU-specific knowledge out of the driver; use HMCP primitives only.
2. Put the driver in the most specific category folder.
3. Give each part a stable lowercase catalog key.
4. Keep default addresses and common configuration in metadata.
5. Expose only safe, intentional high-level operations through the manager whitelist.
6. Validate arguments before generating bus traffic.
7. Chunk transfers to stay within target/HMCP limits.
8. Keep manufacturer-specific initialization and conversion formulas in the gateway driver.
9. Avoid duplicating a complete MCU driver when a short register sequence is sufficient.
10. Add tests before promoting a driver as verified hardware support.

## Planned categories

The catalog is intended to grow across:

- sensors: IMUs, environmental, light, pressure, current, distance, biomedical sensors
- displays: OLED, LCD, TFT and LED drivers
- expanders: GPIO, PWM and port expanders
- chips: EEPROM, FRAM, ADC/DAC, RTC and mixed-signal ICs
- storage: external flash, EEPROM, FRAM and SD-related devices
- actuators: motor drivers, relay boards, servo controllers and power drivers
- devices: composite modules that do not fit one hardware category

The catalog can become large without increasing MCU flash consumption because the device-specific logic executes in the Python gateway.
