#ifndef HMCP_HAL_H
#define HMCP_HAL_H

#include "hmcp.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef hmcp_status_t (*hmcp_gpio_config_fn)(uint16_t pin, uint8_t mode, uint8_t pull);
typedef hmcp_status_t (*hmcp_gpio_write_fn)(uint16_t pin, uint8_t value);
typedef hmcp_status_t (*hmcp_gpio_read_fn)(uint16_t pin, uint8_t *value);

typedef struct {
  hmcp_gpio_config_fn config;
  hmcp_gpio_write_fn write;
  hmcp_gpio_read_fn read;
} hmcp_gpio_hal_t;

void hmcp_hal_register_gpio(const hmcp_gpio_hal_t *gpio);
void hmcp_hal_unregister_gpio(void);
hmcp_status_t hmcp_hal_dispatch(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len);

#ifdef __cplusplus
}
#endif

#endif
