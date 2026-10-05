# Gateway Device Catalog

The gateway device catalog keeps common sensor, display, memory, expander and actuator sequences on the host instead of consuming MCU flash.

The MCU only needs generic HMCP primitives such as GPIO, ADC, PWM, I2C, SPI and UART. The Python gateway combines those primitives into known device protocols.

```text
python-gateway/hmcp/catalog/
  base.py
  registry.py
  manager.py
  discovery.py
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

A small MCU should not need to embed drivers for thousands of possible peripherals. HMCP provides a small set of reusable bus operations. The gateway contains the larger knowledge base: register maps, initialization sequences, scaling rules, page boundaries, display framing, safe identification probes and common device workflows.

This means the same MCU firmware can work with new catalog devices without reflashing, as long as the required generic HMCP peripheral capability already exists.

## Built-in catalog entries

| Key | Category | Interface | Common addresses | High-level operations |
| --- | --- | --- | --- | --- |
| `mpu6050` | sensors | I2C | `0x68`, `0x69` | `initialize`, `who_am_i`, `read_motion` |
| `ssd1306` | displays | I2C | `0x3C`, `0x3D` | `initialize`, `set_contrast`, `invert`, `write_framebuffer`, `clear` |
| `pcf8574` | expanders | I2C | `0x20..0x27`, `0x38..0x3F` | `write_port`, `read_port`, `write_pin` |
| `at24cxx` | chips | I2C | `0x50..0x57` | `read_bytes`, `write_bytes` |

## MCP tools

`gateway_catalog_list()` returns all catalog entries, their category, interfaces, common addresses and whitelisted operations.

`gateway_device_call(device, operation, config_json, args_json)` executes a known high-level sequence.

`gateway_i2c_scan(bus, speed_hz, start_address, end_address)` scans a 7-bit I2C range, returns responding addresses, and runs safe catalog identification probes.

`gateway_i2c_identify(address, bus, speed_hz)` re-checks one address and returns confidence-ranked catalog matches.

## Safe I2C discovery

The discovery layer is intentionally conservative.

1. It scans only normal 7-bit addresses `0x08..0x77`.
2. Address presence is tested with an empty I2C write transaction, so no data byte is written.
3. A catalog driver may provide a `safe_probe` method for stronger identification.
4. `safe_probe` must not modify persistent memory or normal device configuration.
5. Read-only identity registers are preferred when available.
6. If a device has no unique safe identity register, only address-family evidence is returned and confidence remains low.
7. Unknown responding devices are reported without being forced into a catalog match.

Confidence meanings:

| Label | Typical meaning |
| --- | --- |
| `high` | Read-only unique or near-unique identity register matched |
| `medium` | Multiple independent safe signals matched |
| `low` | Address/family heuristic only |
| `none` | No catalog match |

Current identification behavior:

| Device | Probe | Confidence |
| --- | --- | --- |
| MPU6050 | Read register `0x75` (`WHO_AM_I`) | High when value is `0x68`/`0x69` |
| SSD1306 | Address family only (`0x3C`/`0x3D`) | Low |
| PCF8574 | Address family only | Low |
| AT24Cxx | Address family only | Low |

Example scan:

```text
gateway_i2c_scan(
  bus=0,
  speed_hz=100000,
  start_address=8,
  end_address=119
)
```

Example result shape:

```json
{
  "addresses_hex": ["0x3C", "0x50", "0x68"],
  "devices": [
    {
      "address_hex": "0x3C",
      "best_match": {
        "key": "ssd1306",
        "confidence_label": "low"
      }
    },
    {
      "address_hex": "0x50",
      "best_match": {
        "key": "at24cxx",
        "confidence_label": "low"
      }
    },
    {
      "address_hex": "0x68",
      "best_match": {
        "key": "mpu6050",
        "confidence_label": "high",
        "details": {"who_am_i": 104}
      }
    }
  ]
}
```

A low-confidence match is a suggestion, not proof. For example `0x3C` is common for SSD1306 modules but other devices can legally use the same address.

## Device call examples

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
4. Put default and candidate addresses in metadata.
5. Expose only safe, intentional high-level operations through the manager whitelist.
6. Validate arguments before generating bus traffic.
7. Chunk transfers to stay within target/HMCP limits.
8. Keep manufacturer-specific initialization and conversion formulas in the gateway driver.
9. Avoid duplicating a complete MCU driver when a short register sequence is sufficient.
10. If implementing `safe_probe`, never change persistent device state and prefer read-only identity registers.
11. Treat address-only identification as low confidence.
12. Add tests before promoting a driver as verified hardware support.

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
