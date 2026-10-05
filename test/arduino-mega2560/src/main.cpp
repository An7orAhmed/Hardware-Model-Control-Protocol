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
  return hmcp_descriptor_handle(&hmcp_board_arduino_mega2560, req, out, out_len);
}

static HardwareSerial *uart_for_bus(uint8_t bus) {
  switch (bus) {
    case 0: return &Serial;
    case 1: return &Serial1;
    case 2: return &Serial2;
    case 3: return &Serial3;
    default: return nullptr;
  }
}

static bool serial_config(uint8_t data_bits, uint8_t stop_bits, uint8_t parity, uint8_t *config) {
  if (!config || data_bits < 5u || data_bits > 8u || stop_bits < 1u || stop_bits > 2u || parity > 2u)
    return false;

  if (data_bits == 5u && parity == HMCP_UART_PARITY_NONE && stop_bits == 1u) *config = SERIAL_5N1;
  else if (data_bits == 6u && parity == HMCP_UART_PARITY_NONE && stop_bits == 1u) *config = SERIAL_6N1;
  else if (data_bits == 7u && parity == HMCP_UART_PARITY_NONE && stop_bits == 1u) *config = SERIAL_7N1;
  else if (data_bits == 8u && parity == HMCP_UART_PARITY_NONE && stop_bits == 1u) *config = SERIAL_8N1;
  else if (data_bits == 5u && parity == HMCP_UART_PARITY_EVEN && stop_bits == 1u) *config = SERIAL_5E1;
  else if (data_bits == 6u && parity == HMCP_UART_PARITY_EVEN && stop_bits == 1u) *config = SERIAL_6E1;
  else if (data_bits == 7u && parity == HMCP_UART_PARITY_EVEN && stop_bits == 1u) *config = SERIAL_7E1;
  else if (data_bits == 8u && parity == HMCP_UART_PARITY_EVEN && stop_bits == 1u) *config = SERIAL_8E1;
  else if (data_bits == 5u && parity == HMCP_UART_PARITY_ODD && stop_bits == 1u) *config = SERIAL_5O1;
  else if (data_bits == 6u && parity == HMCP_UART_PARITY_ODD && stop_bits == 1u) *config = SERIAL_6O1;
  else if (data_bits == 7u && parity == HMCP_UART_PARITY_ODD && stop_bits == 1u) *config = SERIAL_7O1;
  else if (data_bits == 8u && parity == HMCP_UART_PARITY_ODD && stop_bits == 1u) *config = SERIAL_8O1;
  else if (data_bits == 5u && parity == HMCP_UART_PARITY_NONE && stop_bits == 2u) *config = SERIAL_5N2;
  else if (data_bits == 6u && parity == HMCP_UART_PARITY_NONE && stop_bits == 2u) *config = SERIAL_6N2;
  else if (data_bits == 7u && parity == HMCP_UART_PARITY_NONE && stop_bits == 2u) *config = SERIAL_7N2;
  else if (data_bits == 8u && parity == HMCP_UART_PARITY_NONE && stop_bits == 2u) *config = SERIAL_8N2;
  else if (data_bits == 5u && parity == HMCP_UART_PARITY_EVEN && stop_bits == 2u) *config = SERIAL_5E2;
  else if (data_bits == 6u && parity == HMCP_UART_PARITY_EVEN && stop_bits == 2u) *config = SERIAL_6E2;
  else if (data_bits == 7u && parity == HMCP_UART_PARITY_EVEN && stop_bits == 2u) *config = SERIAL_7E2;
  else if (data_bits == 8u && parity == HMCP_UART_PARITY_EVEN && stop_bits == 2u) *config = SERIAL_8E2;
  else if (data_bits == 5u && parity == HMCP_UART_PARITY_ODD && stop_bits == 2u) *config = SERIAL_5O2;
  else if (data_bits == 6u && parity == HMCP_UART_PARITY_ODD && stop_bits == 2u) *config = SERIAL_6O2;
  else if (data_bits == 7u && parity == HMCP_UART_PARITY_ODD && stop_bits == 2u) *config = SERIAL_7O2;
  else if (data_bits == 8u && parity == HMCP_UART_PARITY_ODD && stop_bits == 2u) *config = SERIAL_8O2;
  else return false;
  return true;
}

static hmcp_status_t mega_uart_init(uint8_t bus, uint32_t baud, uint8_t data_bits, uint8_t stop_bits, uint8_t parity) {
  HardwareSerial *serial = uart_for_bus(bus);
  uint8_t config;
  if (!serial || baud == 0u) return HMCP_ERR_INVALID_ARG;
  if (bus == 0u) return HMCP_ERR_CONFLICT;
  if (!serial_config(data_bits, stop_bits, parity, &config)) return HMCP_ERR_UNSUPPORTED;
  serial->begin(baud, config);
  return HMCP_OK;
}

static hmcp_status_t mega_uart_write(uint8_t bus, const uint8_t *data, uint16_t len, uint16_t *written_len) {
  HardwareSerial *serial = uart_for_bus(bus);
  if (!serial || !written_len || (!data && len)) return HMCP_ERR_INVALID_ARG;
  if (bus == 0u) return HMCP_ERR_CONFLICT;
  size_t n = serial->write(data, len);
  *written_len = (uint16_t)n;
  return n == len ? HMCP_OK : HMCP_ERR_INTERNAL;
}

static hmcp_status_t mega_uart_read(uint8_t bus, uint8_t *data, uint16_t max_len, uint16_t *read_len) {
  HardwareSerial *serial = uart_for_bus(bus);
  uint16_t n = 0u;
  if (!serial || !data || !read_len) return HMCP_ERR_INVALID_ARG;
  if (bus == 0u) return HMCP_ERR_CONFLICT;
  while (serial->available() && n < max_len)
    data[n++] = (uint8_t)serial->read();
  *read_len = n;
  return HMCP_OK;
}

static void handle_pkt() {
  hmcp_packet_t p;
  uint8_t body[HMCP_MAX_PAYLOAD + 1];
  uint16_t body_len = 0u;
  hmcp_status_t st = hmcp_parse(rx, pos, &p);
  if (st != HMCP_OK) return;
  st = hmcp_dispatch(&p, body + 1, &body_len);
  body[0] = (uint8_t)st;
  size_t n = hmcp_encode(HMCP_FLAG_RESPONSE, p.seq, p.cmd, body, (uint16_t)(body_len + 1u), tx, sizeof(tx));
  if (n) Serial.write(tx, n);
}

void setup() {
  Serial.begin(115200);

  hmcp_device_t d;
  d.vendor = hmcp_board_arduino_mega2560.vendor;
  d.family = hmcp_board_arduino_mega2560.family;
  d.device = hmcp_board_arduino_mega2560.device;
  d.fw_version = 0x0001;
  d.caps = 0u;
  hmcp_set_device(&d);
  hmcp_set_handler(board_handler);

  /* HMCP itself is transported over UART0, so UART0 is exclusive. UART1-3
   * remain available to agents through the generic UART HAL. */
  hmcp_hal_claim_resource(HMCP_RESOURCE_UART, 0u, HMCP_RESOURCE_CLAIM_EXCLUSIVE);

  hmcp_uart_hal_t uart = { mega_uart_init, mega_uart_write, mega_uart_read };
  hmcp_hal_register_uart(&uart);
}

void loop() {
  while (Serial.available()) {
    uint8_t b = (uint8_t)Serial.read();
    if (pos == 0u && b != HMCP_MAGIC) continue;
    rx[pos++] = b;
    if (pos >= HMCP_HEADER_SIZE) {
      uint16_t len = (uint16_t)rx[6] | ((uint16_t)rx[7] << 8);
      size_t total = HMCP_HEADER_SIZE + len + HMCP_CRC_SIZE;
      if (len > HMCP_MAX_PAYLOAD || total > sizeof(rx)) { pos = 0u; continue; }
      if (pos == total) { handle_pkt(); pos = 0u; }
    }
  }
}
