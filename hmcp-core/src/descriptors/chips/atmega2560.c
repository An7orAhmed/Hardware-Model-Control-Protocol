#include "hmcp_descriptor.h"

const hmcp_descriptor_t hmcp_chip_atmega2560 = {
  .vendor = 0x0001,
  .family = 0x0001,
  .device = 0x2560,
  .board = 0x0000,
  .pin_count = 0,
  .adc_channels = 16,
  .pwm_channels = 15,
  .i2c_count = 1,
  .spi_count = 1,
  .uart_count = 4,
  .pins = 0,
  .buses = 0,
  .bus_count = 0
};
