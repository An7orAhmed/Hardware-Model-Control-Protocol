#include "hmcp_descriptor.h"

const hmcp_descriptor_t hmcp_chip_atmega328p = {
  .vendor = 0x0001,
  .family = 0x0001,
  .device = 0x0328,
  .board = 0x0000,
  .pin_count = 0,
  .adc_channels = 8,
  .pwm_channels = 6,
  .i2c_count = 1,
  .spi_count = 1,
  .uart_count = 1,
  .pins = 0,
  .buses = 0,
  .bus_count = 0
};
