#include <Arduino.h>
extern "C" {
#include "hmcp.h"
#include "hmcp_descriptor.h"
#include "hmcp_hal.h"
}

static uint8_t rx[HMCP_HEADER_SIZE + HMCP_MAX_PAYLOAD + HMCP_CRC_SIZE];
static uint8_t tx[HMCP_HEADER_SIZE + HMCP_MAX_PAYLOAD + HMCP_CRC_SIZE];
static size_t pos = 0;

static hmcp_status_t board_handler(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len) {
  return hmcp_descriptor_handle(&hmcp_board_arduino_uno, req, out, out_len);
}

static bool valid_uno_pin(uint16_t pin) {
  return pin < hmcp_board_arduino_uno.pin_count;
}

static hmcp_status_t uno_gpio_config(uint16_t pin, uint8_t mode, uint8_t pull) {
  if (!valid_uno_pin(pin))
    return HMCP_ERR_INVALID_ARG;

  if (mode == 0u) {
    if (pull == 0u)
      pinMode((uint8_t)pin, INPUT);
    else if (pull == 1u)
      pinMode((uint8_t)pin, INPUT_PULLUP);
    else
      return HMCP_ERR_UNSUPPORTED;
    return HMCP_OK;
  }

  if (mode == 1u) {
    if (pull != 0u)
      return HMCP_ERR_INVALID_ARG;
    pinMode((uint8_t)pin, OUTPUT);
    return HMCP_OK;
  }

  return HMCP_ERR_INVALID_ARG;
}

static hmcp_status_t uno_gpio_write(uint16_t pin, uint8_t value) {
  if (!valid_uno_pin(pin))
    return HMCP_ERR_INVALID_ARG;
  digitalWrite((uint8_t)pin, value ? HIGH : LOW);
  return HMCP_OK;
}

static hmcp_status_t uno_gpio_read(uint16_t pin, uint8_t *value) {
  if (!valid_uno_pin(pin) || !value)
    return HMCP_ERR_INVALID_ARG;
  *value = digitalRead((uint8_t)pin) == HIGH ? 1u : 0u;
  return HMCP_OK;
}

static void handle_pkt() {
  hmcp_packet_t p;
  uint8_t body[HMCP_MAX_PAYLOAD + 1];
  uint16_t body_len = 0;
  hmcp_status_t st = hmcp_parse(rx, pos, &p);

  if (st != HMCP_OK)
    return;

  st = hmcp_dispatch(&p, body + 1, &body_len);
  body[0] = (uint8_t)st;

  size_t n = hmcp_encode(0x01, p.seq, p.cmd, body, body_len + 1, tx, sizeof(tx));
  if (n)
    Serial.write(tx, n);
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

  hmcp_gpio_hal_t gpio;
  gpio.config = uno_gpio_config;
  gpio.write = uno_gpio_write;
  gpio.read = uno_gpio_read;
  hmcp_hal_register_gpio(&gpio);
}

void loop() {
  while (Serial.available()) {
    uint8_t b = (uint8_t)Serial.read();

    if (pos == 0 && b != HMCP_MAGIC)
      continue;

    rx[pos++] = b;

    if (pos >= HMCP_HEADER_SIZE) {
      uint16_t len = (uint16_t)rx[6] | ((uint16_t)rx[7] << 8);
      size_t total = HMCP_HEADER_SIZE + len + HMCP_CRC_SIZE;

      if (len > HMCP_MAX_PAYLOAD || total > sizeof(rx)) {
        pos = 0;
        continue;
      }

      if (pos == total) {
        handle_pkt();
        pos = 0;
      }
    }
  }
}
