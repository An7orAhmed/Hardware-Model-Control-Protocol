#include "hmcp_hal.h"
#include <string.h>

typedef struct {
  uint8_t active;
  uint8_t type;
  uint8_t instance;
  uint8_t flags;
} hmcp_resource_claim_t;

static hmcp_gpio_hal_t gpio_hal;
static hmcp_adc_hal_t adc_hal;
static hmcp_pwm_hal_t pwm_hal;
static hmcp_timer_hal_t timer_hal;
static hmcp_interrupt_hal_t interrupt_hal;
static hmcp_i2c_hal_t i2c_hal;
static hmcp_spi_hal_t spi_hal;
static hmcp_uart_hal_t uart_hal;
static uint8_t gpio_registered;
static uint8_t adc_registered;
static uint8_t pwm_registered;
static uint8_t timer_registered;
static uint8_t interrupt_registered;
static uint8_t i2c_registered;
static uint8_t spi_registered;
static uint8_t uart_registered;
static hmcp_resource_claim_t resource_claims[HMCP_MAX_RESOURCE_CLAIMS];

static uint16_t rd16(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rd32(const uint8_t *p) {
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

static void wr16(uint8_t *p, uint16_t v) {
  p[0] = (uint8_t)(v & 0xffu);
  p[1] = (uint8_t)(v >> 8);
}

hmcp_status_t hmcp_hal_claim_resource(uint8_t type, uint8_t instance, uint8_t flags) {
  uint8_t i;
  int8_t free_slot = -1;
  if ((flags & (uint8_t)~HMCP_RESOURCE_CLAIM_EXCLUSIVE) != 0u)
    return HMCP_ERR_INVALID_ARG;
  if ((flags & HMCP_RESOURCE_CLAIM_EXCLUSIVE) == 0u)
    return HMCP_OK;
  for (i = 0u; i < HMCP_MAX_RESOURCE_CLAIMS; ++i) {
    if (!resource_claims[i].active) {
      if (free_slot < 0) free_slot = (int8_t)i;
      continue;
    }
    if (resource_claims[i].type == type && resource_claims[i].instance == instance)
      return HMCP_ERR_CONFLICT;
  }
  if (free_slot < 0) return HMCP_ERR_BUSY;
  resource_claims[(uint8_t)free_slot].active = 1u;
  resource_claims[(uint8_t)free_slot].type = type;
  resource_claims[(uint8_t)free_slot].instance = instance;
  resource_claims[(uint8_t)free_slot].flags = flags;
  return HMCP_OK;
}

void hmcp_hal_release_resource(uint8_t type, uint8_t instance) {
  uint8_t i;
  for (i = 0u; i < HMCP_MAX_RESOURCE_CLAIMS; ++i) {
    if (resource_claims[i].active && resource_claims[i].type == type && resource_claims[i].instance == instance) {
      memset(&resource_claims[i], 0, sizeof(resource_claims[i]));
      return;
    }
  }
}

uint8_t hmcp_hal_resource_conflicts(uint8_t type, uint8_t instance) {
  uint8_t i;
  for (i = 0u; i < HMCP_MAX_RESOURCE_CLAIMS; ++i) {
    if (resource_claims[i].active && resource_claims[i].type == type && resource_claims[i].instance == instance &&
        (resource_claims[i].flags & HMCP_RESOURCE_CLAIM_EXCLUSIVE) != 0u)
      return 1u;
  }
  return 0u;
}

void hmcp_hal_register_gpio(const hmcp_gpio_hal_t *gpio) {
  if (!gpio || !gpio->config || !gpio->write || !gpio->read) return;
  gpio_hal = *gpio; gpio_registered = 1u; hmcp_add_capabilities(HMCP_CAP_GPIO);
}
void hmcp_hal_unregister_gpio(void) { memset(&gpio_hal, 0, sizeof(gpio_hal)); gpio_registered = 0u; hmcp_remove_capabilities(HMCP_CAP_GPIO); }

void hmcp_hal_register_adc(const hmcp_adc_hal_t *adc) {
  if (!adc || !adc->read) return;
  adc_hal = *adc; adc_registered = 1u; hmcp_add_capabilities(HMCP_CAP_ADC);
}
void hmcp_hal_unregister_adc(void) { memset(&adc_hal, 0, sizeof(adc_hal)); adc_registered = 0u; hmcp_remove_capabilities(HMCP_CAP_ADC); }

void hmcp_hal_register_pwm(const hmcp_pwm_hal_t *pwm) {
  if (!pwm || !pwm->write) return;
  pwm_hal = *pwm; pwm_registered = 1u; hmcp_add_capabilities(HMCP_CAP_PWM);
}
void hmcp_hal_unregister_pwm(void) { memset(&pwm_hal, 0, sizeof(pwm_hal)); pwm_registered = 0u; hmcp_remove_capabilities(HMCP_CAP_PWM); }

void hmcp_hal_register_timer(const hmcp_timer_hal_t *timer) {
  if (!timer || !timer->start || !timer->stop) return;
  timer_hal = *timer; timer_registered = 1u; hmcp_add_capabilities(HMCP_CAP_TIMER);
}
void hmcp_hal_unregister_timer(void) { memset(&timer_hal, 0, sizeof(timer_hal)); timer_registered = 0u; hmcp_remove_capabilities(HMCP_CAP_TIMER); }

void hmcp_hal_register_interrupt(const hmcp_interrupt_hal_t *interrupts) {
  if (!interrupts || !interrupts->watch || !interrupts->unwatch) return;
  interrupt_hal = *interrupts; interrupt_registered = 1u; hmcp_add_capabilities(HMCP_CAP_INTERRUPT);
}
void hmcp_hal_unregister_interrupt(void) { memset(&interrupt_hal, 0, sizeof(interrupt_hal)); interrupt_registered = 0u; hmcp_remove_capabilities(HMCP_CAP_INTERRUPT); }

void hmcp_hal_register_i2c(const hmcp_i2c_hal_t *i2c) {
  if (!i2c || !i2c->init || !i2c->write || !i2c->read || !i2c->write_read) return;
  i2c_hal = *i2c; i2c_registered = 1u; hmcp_add_capabilities(HMCP_CAP_I2C);
}
void hmcp_hal_unregister_i2c(void) { memset(&i2c_hal, 0, sizeof(i2c_hal)); i2c_registered = 0u; hmcp_remove_capabilities(HMCP_CAP_I2C); }

void hmcp_hal_register_spi(const hmcp_spi_hal_t *spi) {
  if (!spi || !spi->init || !spi->transfer) return;
  spi_hal = *spi; spi_registered = 1u; hmcp_add_capabilities(HMCP_CAP_SPI);
}
void hmcp_hal_unregister_spi(void) { memset(&spi_hal, 0, sizeof(spi_hal)); spi_registered = 0u; hmcp_remove_capabilities(HMCP_CAP_SPI); }

void hmcp_hal_register_uart(const hmcp_uart_hal_t *uart) {
  if (!uart || !uart->init || !uart->write || !uart->read) return;
  uart_hal = *uart; uart_registered = 1u; hmcp_add_capabilities(HMCP_CAP_UART);
}
void hmcp_hal_unregister_uart(void) { memset(&uart_hal, 0, sizeof(uart_hal)); uart_registered = 0u; hmcp_remove_capabilities(HMCP_CAP_UART); }

hmcp_status_t hmcp_hal_dispatch(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len) {
  uint16_t pin, address, len, write_len, read_len, actual_len, adc_value, pwm_value, pwm_max;
  uint8_t bus, value;
  hmcp_status_t st;

  if (!req || !out || !out_len) return HMCP_ERR_INVALID_ARG;

  switch (req->cmd) {
    case HMCP_CMD_GPIO_CONFIG:
      if (req->len != 3u) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_GPIO, req->payload[0])) return HMCP_ERR_CONFLICT;
      if (!gpio_registered) return HMCP_ERR_UNSUPPORTED;
      *out_len = 0u;
      return gpio_hal.config(req->payload[0], req->payload[1], req->payload[2]);

    case HMCP_CMD_GPIO_WRITE:
      if (req->len != 2u || req->payload[1] > 1u) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_GPIO, req->payload[0])) return HMCP_ERR_CONFLICT;
      if (!gpio_registered) return HMCP_ERR_UNSUPPORTED;
      *out_len = 0u;
      return gpio_hal.write(req->payload[0], req->payload[1]);

    case HMCP_CMD_GPIO_READ:
      if (req->len != 1u) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_GPIO, req->payload[0])) return HMCP_ERR_CONFLICT;
      if (!gpio_registered) return HMCP_ERR_UNSUPPORTED;
      value = 0u;
      st = gpio_hal.read(req->payload[0], &value);
      if (st != HMCP_OK) return st;
      out[0] = value ? 1u : 0u;
      *out_len = 1u;
      return HMCP_OK;

    case HMCP_CMD_ADC_READ:
      if (req->len != 1u) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_ADC, req->payload[0])) return HMCP_ERR_CONFLICT;
      if (!adc_registered) return HMCP_ERR_UNSUPPORTED;
      adc_value = 0u;
      st = adc_hal.read(req->payload[0], &adc_value);
      if (st != HMCP_OK) return st;
      wr16(out, adc_value);
      *out_len = 2u;
      return HMCP_OK;

    case HMCP_CMD_PWM_WRITE:
      if (req->len != 5u) return HMCP_ERR_INVALID_ARG;
      pin = req->payload[0];
      pwm_value = rd16(req->payload + 1);
      pwm_max = rd16(req->payload + 3);
      if (pwm_max == 0u || pwm_value > pwm_max) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_PWM, (uint8_t)pin) || hmcp_hal_resource_conflicts(HMCP_RESOURCE_GPIO, (uint8_t)pin)) return HMCP_ERR_CONFLICT;
      if (!pwm_registered) return HMCP_ERR_UNSUPPORTED;
      *out_len = 0u;
      return pwm_hal.write(pin, pwm_value, pwm_max);

    case HMCP_CMD_TIMER_START:
      if (req->len != 6u || req->payload[5] > 1u || rd32(req->payload + 1) == 0u) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_TIMER, req->payload[0])) return HMCP_ERR_CONFLICT;
      if (!timer_registered) return HMCP_ERR_UNSUPPORTED;
      *out_len = 0u;
      return timer_hal.start(req->payload[0], rd32(req->payload + 1), req->payload[5]);

    case HMCP_CMD_TIMER_STOP:
      if (req->len != 1u) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_TIMER, req->payload[0])) return HMCP_ERR_CONFLICT;
      if (!timer_registered) return HMCP_ERR_UNSUPPORTED;
      *out_len = 0u;
      return timer_hal.stop(req->payload[0]);

    case HMCP_CMD_GPIO_WATCH:
      if (req->len != 2u || req->payload[1] < 1u || req->payload[1] > 3u) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_GPIO, req->payload[0])) return HMCP_ERR_CONFLICT;
      if (!interrupt_registered) return HMCP_ERR_UNSUPPORTED;
      *out_len = 0u;
      return interrupt_hal.watch(req->payload[0], req->payload[1]);

    case HMCP_CMD_GPIO_UNWATCH:
      if (req->len != 1u) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_GPIO, req->payload[0])) return HMCP_ERR_CONFLICT;
      if (!interrupt_registered) return HMCP_ERR_UNSUPPORTED;
      *out_len = 0u;
      return interrupt_hal.unwatch(req->payload[0]);

    case HMCP_CMD_I2C_INIT:
      if (req->len != 5u) return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0];
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_I2C, bus)) return HMCP_ERR_CONFLICT;
      if (!i2c_registered) return HMCP_ERR_UNSUPPORTED;
      *out_len = 0u;
      return i2c_hal.init(bus, rd32(req->payload + 1));

    case HMCP_CMD_I2C_WRITE:
      if (req->len < 3u) return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0]; address = rd16(req->payload + 1);
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_I2C, bus)) return HMCP_ERR_CONFLICT;
      if (!i2c_registered) return HMCP_ERR_UNSUPPORTED;
      *out_len = 0u;
      return i2c_hal.write(bus, address, req->payload + 3, (uint16_t)(req->len - 3u));

    case HMCP_CMD_I2C_READ:
      if (req->len != 5u) return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0]; address = rd16(req->payload + 1); len = rd16(req->payload + 3);
      if (len > 255u) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_I2C, bus)) return HMCP_ERR_CONFLICT;
      if (!i2c_registered) return HMCP_ERR_UNSUPPORTED;
      actual_len = 0u;
      st = i2c_hal.read(bus, address, out, len, &actual_len);
      if (st != HMCP_OK) return st;
      if (actual_len > len) return HMCP_ERR_INTERNAL;
      *out_len = actual_len;
      return HMCP_OK;

    case HMCP_CMD_I2C_WRITE_READ:
      if (req->len < 7u) return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0]; address = rd16(req->payload + 1); write_len = rd16(req->payload + 3); read_len = rd16(req->payload + 5);
      if ((uint32_t)7u + write_len != req->len || read_len > 255u) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_I2C, bus)) return HMCP_ERR_CONFLICT;
      if (!i2c_registered) return HMCP_ERR_UNSUPPORTED;
      actual_len = 0u;
      st = i2c_hal.write_read(bus, address, req->payload + 7, write_len, out, read_len, &actual_len);
      if (st != HMCP_OK) return st;
      if (actual_len > read_len) return HMCP_ERR_INTERNAL;
      *out_len = actual_len;
      return HMCP_OK;

    case HMCP_CMD_SPI_INIT:
      if (req->len != 7u || req->payload[5] > 3u || req->payload[6] > 1u) return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0];
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_SPI, bus)) return HMCP_ERR_CONFLICT;
      if (!spi_registered) return HMCP_ERR_UNSUPPORTED;
      *out_len = 0u;
      return spi_hal.init(bus, rd32(req->payload + 1), req->payload[5], req->payload[6]);

    case HMCP_CMD_SPI_TRANSFER:
      if (req->len < 3u) return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0]; len = rd16(req->payload + 1);
      if ((uint32_t)3u + len != req->len) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_SPI, bus)) return HMCP_ERR_CONFLICT;
      if (!spi_registered) return HMCP_ERR_UNSUPPORTED;
      st = spi_hal.transfer(bus, req->payload + 3, out, len);
      if (st != HMCP_OK) return st;
      *out_len = len;
      return HMCP_OK;

    case HMCP_CMD_UART_INIT:
      if (req->len != 8u) return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0];
      if (rd32(req->payload + 1) == 0u || req->payload[5] < 5u || req->payload[5] > 9u || req->payload[6] < 1u || req->payload[6] > 2u || req->payload[7] > 2u)
        return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_UART, bus)) return HMCP_ERR_CONFLICT;
      if (!uart_registered) return HMCP_ERR_UNSUPPORTED;
      *out_len = 0u;
      return uart_hal.init(bus, rd32(req->payload + 1), req->payload[5], req->payload[6], req->payload[7]);

    case HMCP_CMD_UART_WRITE:
      if (req->len < 1u) return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0];
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_UART, bus)) return HMCP_ERR_CONFLICT;
      if (!uart_registered) return HMCP_ERR_UNSUPPORTED;
      actual_len = 0u;
      st = uart_hal.write(bus, req->payload + 1, (uint16_t)(req->len - 1u), &actual_len);
      if (st != HMCP_OK) return st;
      if (actual_len != (uint16_t)(req->len - 1u)) return HMCP_ERR_INTERNAL;
      *out_len = 0u;
      return HMCP_OK;

    case HMCP_CMD_UART_READ:
      if (req->len != 3u) return HMCP_ERR_INVALID_ARG;
      bus = req->payload[0];
      len = rd16(req->payload + 1);
      if (len > 255u) return HMCP_ERR_INVALID_ARG;
      if (hmcp_hal_resource_conflicts(HMCP_RESOURCE_UART, bus)) return HMCP_ERR_CONFLICT;
      if (!uart_registered) return HMCP_ERR_UNSUPPORTED;
      actual_len = 0u;
      st = uart_hal.read(bus, out, len, &actual_len);
      if (st != HMCP_OK) return st;
      if (actual_len > len) return HMCP_ERR_INTERNAL;
      *out_len = actual_len;
      return HMCP_OK;

    default:
      return HMCP_ERR_UNSUPPORTED;
  }
}
