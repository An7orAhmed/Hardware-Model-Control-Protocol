#include "hmcp_hal.h"
#include <string.h>

static hmcp_gpio_hal_t gpio_hal;
static hmcp_i2c_hal_t i2c_hal;
static hmcp_spi_hal_t spi_hal;
static uint8_t gpio_registered;
static uint8_t i2c_registered;
static uint8_t spi_registered;

static uint16_t rd16(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rd32(const uint8_t *p) {
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

void hmcp_hal_register_gpio(const hmcp_gpio_hal_t *gpio) {
  if (!gpio || !gpio->config || !gpio->write || !gpio->read)
    return;
  gpio_hal = *gpio;
  gpio_registered = 1u;
  hmcp_add_capabilities(HMCP_CAP_GPIO);
}

void hmcp_hal_unregister_gpio(void) {
  memset(&gpio_hal, 0, sizeof(gpio_hal));
  gpio_registered = 0u;
  hmcp_remove_capabilities(HMCP_CAP_GPIO);
}

void hmcp_hal_register_i2c(const hmcp_i2c_hal_t *i2c) {
  if (!i2c || !i2c->init || !i2c->write || !i2c->read || !i2c->write_read)
    return;
  i2c_hal = *i2c;
  i2c_registered = 1u;
  hmcp_add_capabilities(HMCP_CAP_I2C);
}

void hmcp_hal_unregister_i2c(void) {
  memset(&i2c_hal, 0, sizeof(i2c_hal));
  i2c_registered = 0u;
  hmcp_remove_capabilities(HMCP_CAP_I2C);
}

void hmcp_hal_register_spi(const hmcp_spi_hal_t *spi) {
  if (!spi || !spi->init || !spi->transfer)
    return;
  spi_hal = *spi;
  spi_registered = 1u;
  hmcp_add_capabilities(HMCP_CAP_SPI);
}

void hmcp_hal_unregister_spi(void) {
  memset(&spi_hal, 0, sizeof(spi_hal));
  spi_registered = 0u;
  hmcp_remove_capabilities(HMCP_CAP_SPI);
}

hmcp_status_t hmcp_hal_dispatch(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len) {
  uint16_t pin;
  uint16_t address;
  uint16_t len;
  uint16_t write_len;
  uint16_t read_len;
  uint16_t actual_len;
  uint8_t bus;
  uint8_t value;
  hmcp_status_t st;

  if (!req || !out || !out_len)
    return HMCP_ERR_INVALID_ARG;

  switch (req->cmd) {
    case HMCP_CMD_GPIO_CONFIG:
      if (!gpio_registered)
        return HMCP_ERR_UNSUPPORTED;
      if (req->len != 3u)
        return HMCP_ERR_INVALID_ARG;
      pin = req->payload[0];
      *out_len = 0u;
      return gpio_hal.config(pin, req->payload[1], req->payload[2]);

    case HMCP_CMD_GPIO_WRITE:
      if (!gpio_registered)
        return HMCP_ERR_UNSUPPORTED;
      if (req->len != 2u || req->payload[1] > 1u)
        return HMCP_ERR_INVALID_ARG;
      pin = req->payload[0];
      *out_len = 0u;
      return gpio_hal.write(pin, req->payload[1]);

    case HMCP_CMD_GPIO_READ:
      if (!gpio_registered)
        return HMCP_ERR_UNSUPPORTED;
      if (req->len != 1u)
        return HMCP_ERR_INVALID_ARG;
      pin = req->payload[0];
      value = 0u;
      st = gpio_hal.read(pin, &value);
      if (st != HMCP_OK)
        return st;
      out[0] = value ? 1u : 0u;
      *out_len = 1u;
      return HMCP_OK;

    case HMCP_CMD_I2C_INIT:
      if (!i2c_registered)
        return HMCP_ERR_UNSUPPORTED;
      if (req->len != 5u)
        return HMCP_ERR_INVALID_ARG;
      *out_len = 0u;
      return i2c_hal.init(req->payload[0], rd32(req->payload + 1));

    case HMCP_CMD_I2C_WRITE:
      if (!i2c_registered)
        return HMCP_ERR_UNSUPPORTED;
      if (req->len < 3u)
        return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0];
      address = rd16(req->payload + 1);
      *out_len = 0u;
      return i2c_hal.write(bus, address, req->payload + 3, (uint16_t)(req->len - 3u));

    case HMCP_CMD_I2C_READ:
      if (!i2c_registered)
        return HMCP_ERR_UNSUPPORTED;
      if (req->len != 5u)
        return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0];
      address = rd16(req->payload + 1);
      len = rd16(req->payload + 3);
      if (len > 255u)
        return HMCP_ERR_INVALID_ARG;
      actual_len = 0u;
      st = i2c_hal.read(bus, address, out, len, &actual_len);
      if (st != HMCP_OK)
        return st;
      if (actual_len > len)
        return HMCP_ERR_INTERNAL;
      *out_len = actual_len;
      return HMCP_OK;

    case HMCP_CMD_I2C_WRITE_READ:
      if (!i2c_registered)
        return HMCP_ERR_UNSUPPORTED;
      if (req->len < 7u)
        return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0];
      address = rd16(req->payload + 1);
      write_len = rd16(req->payload + 3);
      read_len = rd16(req->payload + 5);
      if ((uint32_t)7u + write_len != req->len || read_len > 255u)
        return HMCP_ERR_INVALID_ARG;
      actual_len = 0u;
      st = i2c_hal.write_read(bus, address, req->payload + 7, write_len, out, read_len, &actual_len);
      if (st != HMCP_OK)
        return st;
      if (actual_len > read_len)
        return HMCP_ERR_INTERNAL;
      *out_len = actual_len;
      return HMCP_OK;

    case HMCP_CMD_SPI_INIT:
      if (!spi_registered)
        return HMCP_ERR_UNSUPPORTED;
      if (req->len != 7u || req->payload[5] > 3u || req->payload[6] > 1u)
        return HMCP_ERR_INVALID_ARG;
      *out_len = 0u;
      return spi_hal.init(req->payload[0], rd32(req->payload + 1), req->payload[5], req->payload[6]);

    case HMCP_CMD_SPI_TRANSFER:
      if (!spi_registered)
        return HMCP_ERR_UNSUPPORTED;
      if (req->len < 3u)
        return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0];
      len = rd16(req->payload + 1);
      if ((uint32_t)3u + len != req->len)
        return HMCP_ERR_INVALID_ARG;
      st = spi_hal.transfer(bus, req->payload + 3, out, len);
      if (st != HMCP_OK)
        return st;
      *out_len = len;
      return HMCP_OK;

    default:
      return HMCP_ERR_UNSUPPORTED;
  }
}
