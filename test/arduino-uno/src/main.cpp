#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
extern "C" {
#include "hmcp.h"
#include "hmcp_descriptor.h"
#include "hmcp_hal.h"
}

#define HMCP_UNO_WIRE_MAX 32u

static uint8_t rx[HMCP_HEADER_SIZE + HMCP_MAX_PAYLOAD + HMCP_CRC_SIZE];
static uint8_t tx[HMCP_HEADER_SIZE + HMCP_MAX_PAYLOAD + HMCP_CRC_SIZE];
static size_t pos = 0;
static uint32_t spi_speed_hz = 1000000ul;
static uint8_t spi_mode = 0u;
static uint8_t spi_bit_order = 0u;

static hmcp_status_t board_handler(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len) {
  return hmcp_descriptor_handle(&hmcp_board_arduino_uno, req, out, out_len);
}

static bool valid_uno_pin(uint16_t pin) {
  return pin < hmcp_board_arduino_uno.pin_count;
}

static bool uno_pin_has(uint16_t pin, uint32_t cap) {
  if (!valid_uno_pin(pin)) return false;
  return (hmcp_board_arduino_uno.pins[pin].caps & cap) != 0u;
}

static hmcp_status_t uno_gpio_config(uint16_t pin, uint8_t mode, uint8_t pull) {
  if (!valid_uno_pin(pin)) return HMCP_ERR_INVALID_ARG;
  if (mode == 0u) {
    if (pull == 0u) pinMode((uint8_t)pin, INPUT);
    else if (pull == 1u) pinMode((uint8_t)pin, INPUT_PULLUP);
    else return HMCP_ERR_UNSUPPORTED;
    return HMCP_OK;
  }
  if (mode == 1u) {
    if (pull != 0u) return HMCP_ERR_INVALID_ARG;
    pinMode((uint8_t)pin, OUTPUT);
    return HMCP_OK;
  }
  return HMCP_ERR_INVALID_ARG;
}

static hmcp_status_t uno_gpio_write(uint16_t pin, uint8_t value) {
  if (!valid_uno_pin(pin)) return HMCP_ERR_INVALID_ARG;
  digitalWrite((uint8_t)pin, value ? HIGH : LOW);
  return HMCP_OK;
}

static hmcp_status_t uno_gpio_read(uint16_t pin, uint8_t *value) {
  if (!valid_uno_pin(pin) || !value) return HMCP_ERR_INVALID_ARG;
  *value = digitalRead((uint8_t)pin) == HIGH ? 1u : 0u;
  return HMCP_OK;
}

static hmcp_status_t uno_adc_read(uint8_t channel, uint16_t *value) {
  if (!value || channel >= hmcp_board_arduino_uno.adc_channels) return HMCP_ERR_INVALID_ARG;
  *value = (uint16_t)analogRead((uint8_t)(A0 + channel));
  return HMCP_OK;
}

static hmcp_status_t uno_pwm_write(uint16_t pin, uint16_t value, uint16_t max_value) {
  if (!valid_uno_pin(pin) || !uno_pin_has(pin, HMCP_PIN_CAP_PWM) || max_value == 0u || value > max_value)
    return HMCP_ERR_INVALID_ARG;
  uint32_t scaled = ((uint32_t)value * 255u + (max_value / 2u)) / max_value;
  analogWrite((uint8_t)pin, (uint8_t)scaled);
  return HMCP_OK;
}

static hmcp_status_t uno_i2c_init(uint8_t bus, uint32_t speed_hz) {
  if (bus != 0u || speed_hz == 0u || speed_hz > 400000ul) return HMCP_ERR_INVALID_ARG;
  Wire.begin(); Wire.setClock(speed_hz); return HMCP_OK;
}

static hmcp_status_t uno_i2c_write(uint8_t bus, uint16_t address, const uint8_t *data, uint16_t len) {
  if (bus != 0u || address > 0x7Fu || len > HMCP_UNO_WIRE_MAX) return HMCP_ERR_INVALID_ARG;
  Wire.beginTransmission((uint8_t)address);
  if (len && Wire.write(data, len) != len) return HMCP_ERR_INTERNAL;
  return Wire.endTransmission(true) == 0u ? HMCP_OK : HMCP_ERR_INTERNAL;
}

static hmcp_status_t uno_i2c_read(uint8_t bus, uint16_t address, uint8_t *data, uint16_t len, uint16_t *read_len) {
  if (bus != 0u || address > 0x7Fu || !data || !read_len || len > HMCP_UNO_WIRE_MAX) return HMCP_ERR_INVALID_ARG;
  uint8_t got = Wire.requestFrom((uint8_t)address, (uint8_t)len, (uint8_t)true);
  uint16_t n = 0u;
  while (Wire.available() && n < got) data[n++] = (uint8_t)Wire.read();
  *read_len = n; return HMCP_OK;
}

static hmcp_status_t uno_i2c_write_read(uint8_t bus, uint16_t address, const uint8_t *write_data, uint16_t write_len, uint8_t *read_data, uint16_t read_len, uint16_t *actual_read_len) {
  if (bus != 0u || address > 0x7Fu || write_len > HMCP_UNO_WIRE_MAX || read_len > HMCP_UNO_WIRE_MAX || !actual_read_len)
    return HMCP_ERR_INVALID_ARG;
  Wire.beginTransmission((uint8_t)address);
  if (write_len && Wire.write(write_data, write_len) != write_len) return HMCP_ERR_INTERNAL;
  if (Wire.endTransmission(false) != 0u) return HMCP_ERR_INTERNAL;
  uint8_t got = Wire.requestFrom((uint8_t)address, (uint8_t)read_len, (uint8_t)true);
  uint16_t n = 0u;
  while (Wire.available() && n < got) read_data[n++] = (uint8_t)Wire.read();
  *actual_read_len = n; return HMCP_OK;
}

static hmcp_status_t uno_spi_init(uint8_t bus, uint32_t speed_hz, uint8_t mode, uint8_t bit_order) {
  if (bus != 0u || speed_hz == 0u || speed_hz > 8000000ul || mode > 3u || bit_order > 1u) return HMCP_ERR_INVALID_ARG;
  SPI.begin(); spi_speed_hz = speed_hz; spi_mode = mode; spi_bit_order = bit_order; return HMCP_OK;
}

static hmcp_status_t uno_spi_transfer(uint8_t bus, const uint8_t *tx_data, uint8_t *rx_data, uint16_t len) {
  if (bus != 0u || (!tx_data && len) || (!rx_data && len)) return HMCP_ERR_INVALID_ARG;
  SPI.beginTransaction(SPISettings(spi_speed_hz, spi_bit_order == 0u ? MSBFIRST : LSBFIRST, spi_mode));
  for (uint16_t i = 0; i < len; ++i) rx_data[i] = SPI.transfer(tx_data[i]);
  SPI.endTransaction(); return HMCP_OK;
}

static void handle_pkt() {
  hmcp_packet_t p;
  uint8_t body[HMCP_MAX_PAYLOAD + 1];
  uint16_t body_len = 0;
  hmcp_status_t st = hmcp_parse(rx, pos, &p);
  if (st != HMCP_OK) return;
  st = hmcp_dispatch(&p, body + 1, &body_len);
  body[0] = (uint8_t)st;
  size_t n = hmcp_encode(0x01, p.seq, p.cmd, body, body_len + 1, tx, sizeof(tx));
  if (n) Serial.write(tx, n);
}

void setup() {
  Serial.begin(115200);

  hmcp_device_t d;
  d.vendor = hmcp_board_arduino_uno.vendor;
  d.family = hmcp_board_arduino_uno.family;
  d.device = hmcp_board_arduino_uno.device;
  d.fw_version = 0x0001;
  d.caps = 0;
  hmcp_set_device(&d);
  hmcp_set_handler(board_handler);

  hmcp_gpio_hal_t gpio = { uno_gpio_config, uno_gpio_write, uno_gpio_read };
  hmcp_hal_register_gpio(&gpio);

  hmcp_adc_hal_t adc = { uno_adc_read };
  hmcp_hal_register_adc(&adc);

  hmcp_pwm_hal_t pwm = { uno_pwm_write };
  hmcp_hal_register_pwm(&pwm);

  hmcp_i2c_hal_t i2c = { uno_i2c_init, uno_i2c_write, uno_i2c_read, uno_i2c_write_read };
  hmcp_hal_register_i2c(&i2c);

  hmcp_spi_hal_t spi = { uno_spi_init, uno_spi_transfer };
  hmcp_hal_register_spi(&spi);
}

void loop() {
  while (Serial.available()) {
    uint8_t b = (uint8_t)Serial.read();
    if (pos == 0 && b != HMCP_MAGIC) continue;
    rx[pos++] = b;
    if (pos >= HMCP_HEADER_SIZE) {
      uint16_t len = (uint16_t)rx[6] | ((uint16_t)rx[7] << 8);
      size_t total = HMCP_HEADER_SIZE + len + HMCP_CRC_SIZE;
      if (len > HMCP_MAX_PAYLOAD || total > sizeof(rx)) { pos = 0; continue; }
      if (pos == total) { handle_pkt(); pos = 0; }
    }
  }
}
