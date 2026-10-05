#ifndef HMCP_HAL_H
#define HMCP_HAL_H

#include "hmcp.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef HMCP_MAX_RESOURCE_CLAIMS
#define HMCP_MAX_RESOURCE_CLAIMS 8u
#endif

typedef enum {
  HMCP_RESOURCE_GPIO = 1,
  HMCP_RESOURCE_ADC = 2,
  HMCP_RESOURCE_PWM = 3,
  HMCP_RESOURCE_TIMER = 4,
  HMCP_RESOURCE_I2C = 5,
  HMCP_RESOURCE_SPI = 6,
  HMCP_RESOURCE_UART = 7,
  HMCP_RESOURCE_CAN = 8,
  HMCP_RESOURCE_USB = 9,
  HMCP_RESOURCE_BLE = 10,
  HMCP_RESOURCE_WIFI = 11,
  HMCP_RESOURCE_ETHERNET = 12,
  HMCP_RESOURCE_CUSTOM = 0x80
} hmcp_resource_type_t;

#define HMCP_RESOURCE_CLAIM_EXCLUSIVE 0x01u

typedef hmcp_status_t (*hmcp_gpio_config_fn)(uint16_t pin, uint8_t mode, uint8_t pull);
typedef hmcp_status_t (*hmcp_gpio_write_fn)(uint16_t pin, uint8_t value);
typedef hmcp_status_t (*hmcp_gpio_read_fn)(uint16_t pin, uint8_t *value);
typedef struct { hmcp_gpio_config_fn config; hmcp_gpio_write_fn write; hmcp_gpio_read_fn read; } hmcp_gpio_hal_t;

typedef hmcp_status_t (*hmcp_adc_read_fn)(uint8_t channel, uint16_t *value);
typedef struct { hmcp_adc_read_fn read; } hmcp_adc_hal_t;

typedef hmcp_status_t (*hmcp_pwm_write_fn)(uint16_t pin, uint16_t value, uint16_t max_value);
typedef struct { hmcp_pwm_write_fn write; } hmcp_pwm_hal_t;

typedef hmcp_status_t (*hmcp_timer_start_fn)(uint8_t timer_id, uint32_t period_ms, uint8_t periodic);
typedef hmcp_status_t (*hmcp_timer_stop_fn)(uint8_t timer_id);
typedef struct { hmcp_timer_start_fn start; hmcp_timer_stop_fn stop; } hmcp_timer_hal_t;

typedef hmcp_status_t (*hmcp_gpio_watch_fn)(uint16_t pin, uint8_t edge);
typedef hmcp_status_t (*hmcp_gpio_unwatch_fn)(uint16_t pin);
typedef struct { hmcp_gpio_watch_fn watch; hmcp_gpio_unwatch_fn unwatch; } hmcp_interrupt_hal_t;

typedef hmcp_status_t (*hmcp_i2c_init_fn)(uint8_t bus, uint32_t speed_hz);
typedef hmcp_status_t (*hmcp_i2c_write_fn)(uint8_t bus, uint16_t address, const uint8_t *data, uint16_t len);
typedef hmcp_status_t (*hmcp_i2c_read_fn)(uint8_t bus, uint16_t address, uint8_t *data, uint16_t len, uint16_t *read_len);
typedef hmcp_status_t (*hmcp_i2c_write_read_fn)(uint8_t bus, uint16_t address, const uint8_t *write_data, uint16_t write_len, uint8_t *read_data, uint16_t read_len, uint16_t *actual_read_len);
typedef struct { hmcp_i2c_init_fn init; hmcp_i2c_write_fn write; hmcp_i2c_read_fn read; hmcp_i2c_write_read_fn write_read; } hmcp_i2c_hal_t;

typedef hmcp_status_t (*hmcp_spi_init_fn)(uint8_t bus, uint32_t speed_hz, uint8_t mode, uint8_t bit_order);
typedef hmcp_status_t (*hmcp_spi_transfer_fn)(uint8_t bus, const uint8_t *tx, uint8_t *rx, uint16_t len);
typedef struct { hmcp_spi_init_fn init; hmcp_spi_transfer_fn transfer; } hmcp_spi_hal_t;

typedef hmcp_status_t (*hmcp_uart_init_fn)(uint8_t bus, uint32_t baud, uint8_t data_bits, uint8_t stop_bits, uint8_t parity);
typedef hmcp_status_t (*hmcp_uart_write_fn)(uint8_t bus, const uint8_t *data, uint16_t len, uint16_t *written_len);
typedef hmcp_status_t (*hmcp_uart_read_fn)(uint8_t bus, uint8_t *data, uint16_t max_len, uint16_t *read_len);
typedef struct { hmcp_uart_init_fn init; hmcp_uart_write_fn write; hmcp_uart_read_fn read; } hmcp_uart_hal_t;

void hmcp_hal_register_gpio(const hmcp_gpio_hal_t *gpio);
void hmcp_hal_unregister_gpio(void);
void hmcp_hal_register_adc(const hmcp_adc_hal_t *adc);
void hmcp_hal_unregister_adc(void);
void hmcp_hal_register_pwm(const hmcp_pwm_hal_t *pwm);
void hmcp_hal_unregister_pwm(void);
void hmcp_hal_register_timer(const hmcp_timer_hal_t *timer);
void hmcp_hal_unregister_timer(void);
void hmcp_hal_register_interrupt(const hmcp_interrupt_hal_t *interrupts);
void hmcp_hal_unregister_interrupt(void);
void hmcp_hal_register_i2c(const hmcp_i2c_hal_t *i2c);
void hmcp_hal_unregister_i2c(void);
void hmcp_hal_register_spi(const hmcp_spi_hal_t *spi);
void hmcp_hal_unregister_spi(void);
void hmcp_hal_register_uart(const hmcp_uart_hal_t *uart);
void hmcp_hal_unregister_uart(void);

/* Generic resource claims are used by HMCP transports and other exclusive
 * subsystems. Claim only resources which cannot safely be shared. */
hmcp_status_t hmcp_hal_claim_resource(uint8_t type, uint8_t instance, uint8_t flags);
void hmcp_hal_release_resource(uint8_t type, uint8_t instance);
uint8_t hmcp_hal_resource_conflicts(uint8_t type, uint8_t instance);

hmcp_status_t hmcp_hal_dispatch(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len);

#ifdef __cplusplus
}
#endif

#endif
