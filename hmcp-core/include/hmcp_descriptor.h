#ifndef HMCP_DESCRIPTOR_H
#define HMCP_DESCRIPTOR_H

#include <stdint.h>
#include "hmcp.h"

typedef struct {
  uint16_t id;
  uint32_t caps;
  uint8_t adc_channel;
  uint8_t pwm_channel;
} hmcp_pin_desc_t;

typedef struct {
  uint8_t type;
  uint8_t index;
  uint32_t max_speed_hz;
  uint16_t pin_a;
  uint16_t pin_b;
  uint16_t pin_c;
  uint16_t pin_d;
} hmcp_bus_desc_t;

typedef struct {
  uint16_t vendor;
  uint16_t family;
  uint16_t device;
  uint16_t board;
  uint16_t pin_count;
  uint8_t adc_channels;
  uint8_t pwm_channels;
  uint8_t i2c_count;
  uint8_t spi_count;
  uint8_t uart_count;
  const hmcp_pin_desc_t *pins;
  const hmcp_bus_desc_t *buses;
  uint8_t bus_count;
} hmcp_descriptor_t;

hmcp_status_t hmcp_descriptor_handle(const hmcp_descriptor_t *desc, const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len);

extern const hmcp_descriptor_t hmcp_chip_atmega328p;
extern const hmcp_descriptor_t hmcp_chip_atmega2560;
extern const hmcp_descriptor_t hmcp_board_arduino_uno;
extern const hmcp_descriptor_t hmcp_board_arduino_mega2560;

#endif
