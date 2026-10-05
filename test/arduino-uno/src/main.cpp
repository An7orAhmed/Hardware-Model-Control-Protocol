#include <Arduino.h>
extern "C" {
#include "hmcp.h"
#include "hmcp_descriptor.h"
}

static uint8_t rx[HMCP_HEADER_SIZE + HMCP_MAX_PAYLOAD + HMCP_CRC_SIZE];
static uint8_t tx[HMCP_HEADER_SIZE + HMCP_MAX_PAYLOAD + HMCP_CRC_SIZE];
static size_t pos = 0;

static hmcp_status_t board_handler(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len) {
  return hmcp_descriptor_handle(&hmcp_board_arduino_uno, req, out, out_len);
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
