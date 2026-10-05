#include "hmcp_hal.h"
#include <string.h>

static hmcp_gpio_hal_t gpio_hal;
static uint8_t gpio_registered;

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

hmcp_status_t hmcp_hal_dispatch(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len) {
  uint16_t pin;
  uint8_t value;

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
      {
        hmcp_status_t st = gpio_hal.read(pin, &value);
        if (st != HMCP_OK)
          return st;
      }
      out[0] = value ? 1u : 0u;
      *out_len = 1u;
      return HMCP_OK;

    default:
      return HMCP_ERR_UNSUPPORTED;
  }
}
