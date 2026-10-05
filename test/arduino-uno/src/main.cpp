#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
extern "C" {
#include "hmcp.h"
#include "hmcp_descriptor.h"
#include "hmcp_event.h"
#include "hmcp_hal.h"
}

#define HMCP_UNO_WIRE_MAX 32u
#define HMCP_UNO_TIMER_COUNT 4u

typedef struct {
  uint8_t active;
  uint8_t periodic;
  uint32_t period_ms;
  uint32_t deadline_ms;
} uno_timer_t;

static uint8_t rx[HMCP_HEADER_SIZE + HMCP_MAX_PAYLOAD + HMCP_CRC_SIZE];
static uint8_t tx[HMCP_HEADER_SIZE + HMCP_MAX_PAYLOAD + HMCP_CRC_SIZE];
static size_t pos = 0;
static uint32_t spi_speed_hz = 1000000ul;
static uint8_t spi_mode = 0u;
static uint8_t spi_bit_order = 0u;
static uno_timer_t timers[HMCP_UNO_TIMER_COUNT];
static volatile uint8_t watch_d2;
static volatile uint8_t watch_d3;

static hmcp_status_t board_handler(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len) {
  return hmcp_descriptor_handle(&hmcp_board_arduino_uno, req, out, out_len);
}

static bool valid_uno_pin(uint16_t pin) {
  return pin < hmcp_board_arduino_uno.pin_count;
}

static bool uno_pin_has(uint16_t pin, uint32_t cap) {
  if (!valid_uno_pin(pin)) return false;
  return (hmcp_board_arduino_uno.pins[pin].caps & cap) != 0u;
}

static hmcp_status_t uno_gpio_config(uint16_t pin, uint8_t mode, uint8_t pull) {
  if (!valid_uno_pin(pin)) return HMCP_ERR_INVALID_ARG;
  if (mode == 0u) {
    if (pull == 0u) pinMode((uint8_t)pin, INPUT);
    else if (pull == 1u) pinMode((uint8_t)pin, INPUT_PULLUP);
    else return HMCP_ERR_UNSUPPORTED;
    return HMCP_OK;
  }
  if (mode == 1u) {
    if (pull != 0u) return HMCP_ERR_INVALID_ARG;
    pinMode((uint8_t)pin, OUTPUT);
    return HMCP_OK;
  }
  return HMCP_ERR_INVALID_ARG;
}

static hmcp_status_t uno_gpio_write(uint16_t pin, uint8_t value) {
  if (!valid_uno_pin(pin)) return HMCP_ERR_INVALID_ARG;
  digitalWrite((uint8_t)pin, value ? HIGH : LOW);
  return HMCP_OK;
}

static hmcp_status_t uno_gpio_read(uint16_t pin, uint8_t *value) {
  if (!valid_uno_pin(pin) || !value) return HMCP_ERR_INVALID_ARG;
  *value = digitalRead((uint8_t)pin) == HIGH ? 1u : 0u;
  return HMCP_OK;
}

static hmcp_status_t uno_adc_read(uint8_t channel, uint16_t *value) {
  if (!value || channel >= hmcp_board_arduino_uno.adc_channels) return HMCP_ERR_INVALID_ARG;
  *value = (uint16_t)analogRead((uint8_t)(A0 + channel));
  return HMCP_OK;
}

static hmcp_status_t uno_pwm_write(uint16_t pin, uint16_t value, uint16_t max_value) {
  if (!valid_uno_pin(pin) || !uno_pin_has(pin, HMCP_PIN_CAP_PWM) || max_value == 0u || value > max_value)
    return HMCP_ERR_INVALID_ARG;
  uint32_t scaled = ((uint32_t)value * 255u + (max_value / 2u)) / max_value;
  analogWrite((uint8_t)pin, (uint8_t)scaled);
  return HMCP_OK;
}

static hmcp_status_t uno_timer_start(uint8_t timer_id, uint32_t period_ms, uint8_t periodic) {
  if (timer_id >= HMCP_UNO_TIMER_COUNT || period_ms == 0u || periodic > 1u)
    return HMCP_ERR_INVALID_ARG;
  timers[timer_id].active = 1u;
  timers[timer_id].periodic = periodic;
  timers[timer_id].period_ms = period_ms;
  timers[timer_id].deadline_ms = millis() + period_ms;
  return HMCP_OK;
}

static hmcp_status_t uno_timer_stop(uint8_t timer_id) {
  if (timer_id >= HMCP_UNO_TIMER_COUNT)
    return HMCP_ERR_INVALID_ARG;
  timers[timer_id].active = 0u;
  return HMCP_OK;
}

static void emit_gpio_isr(uint8_t pin) {
  hmcp_event_emit_gpio(pin, digitalRead(pin) == HIGH ? 1u : 0u, millis());
}

static void uno_isr_d2() { if (watch_d2) emit_gpio_isr(2u); }
static void uno_isr_d3() { if (watch_d3) emit_gpio_isr(3u); }

static hmcp_status_t uno_gpio_watch(uint16_t pin, uint8_t edge) {
  int mode;
  if ((pin != 2u && pin != 3u) || edge < 1u || edge > 3u)
    return HMCP_ERR_INVALID_ARG;
  mode = edge == 1u ? RISING : (edge == 2u ? FALLING : CHANGE);
  if (pin == 2u) {
    watch_d2 = 1u;
    attachInterrupt(digitalPinToInterrupt(2), uno_isr_d2, mode);
  } else {
    watch_d3 = 1u;
    attachInterrupt(digitalPinToInterrupt(3), uno_isr_d3, mode);
  }
  return HMCP_OK;
}

static hmcp_status_t uno_gpio_unwatch(uint16_t pin) {
  if (pin == 2u) {
    detachInterrupt(digitalPinToInterrupt(2));
    watch_d2 = 0u;
    return HMCP_OK;
  }
  if (pin == 3u) {
    detachInterrupt(digitalPinToInterrupt(3));
    watch_d3 = 0u;
    return HMCP_OK;
  }
  return HMCP_ERR_INVALID_ARG;
}

static hmcp_status_t uno_i2c_init(uint8_t bus, uint32_t speed_hz) {
  if (bus != 0u || speed_hz == 0u || speed_hz > 400000ul) return HMCP_ERR_INVALID_ARG;
  Wire.begin(); Wire.setClock(speed_hz); return HMCP_OK;
}

static hmcp_status_t uno_i2c_write(uint8_t bus, uint16_t address, const uint8_t *data, uint16_t len) {
  if (bus != 0u || address > 0x7Fu || len > HMCP_UNO_WIRE_MAX) return HMCP_ERR_INVALID_ARG;
  Wire.beginTransmission((uint8_t)address);
  if (len && Wire.write(data, len) != len) return HMCP_ERR_INTERNAL;
  return Wire.endTransmission(true) == 0u ? HMCP_OK : HMCP_ERR_INTERNAL;
}

static hmcp_status_t uno_i2c_read(uint8_t bus, uint16_t address, uint8_t *data, uint16_t len, uint16_t *read_len) {
  if (bus != 0u || address > 0x7Fu || !data || !read_len || len > HMCP_UNO_WIRE_MAX) return HMCP_ERR_INVALID_ARG;
  uint8_t got = Wire.requestFrom((uint8_t)address, (uint8_t)len, (uint8_t)true);
  uint16_t n = 0u;
  while (Wire.available() && n < got) data[n++] = (uint8_t)Wire.read();
  *read_len = n; return HMCP_OK;
}

static hmcp_status_t uno_i2c_write_read(uint8_t bus, uint16_t address, const uint8_t *write_data, uint16_t write_len, uint8_t *read_data, uint16_t read_len, uint16_t *actual_read_len) {
  if (bus != 0u || address > 0x7Fu || write_len > HMCP_UNO_WIRE_MAX || read_len > HMCP_UNO_WIRE_MAX || !actual_read_len)
    return HMCP_ERR_INVALID_ARG;
  Wire.beginTransmission((uint8_t)address);
  if (write_len && Wire.write(write_data, write_len) != write_len) return HMCP_ERR_INTERNAL;
  if (Wire.endTransmission(false) != 0u) return HMCP_ERR_INTERNAL;
  uint8_t got = Wire.requestFrom((uint8_t)address, (uint8_t)read_len, (uint8_t)true);
  uint16_t n = 0u;
  while (Wire.available() && n < got) read_data[n++] = (uint8_t)Wire.read();
  *actual_read_len = n; return HMCP_OK;
}

static hmcp_status_t uno_spi_init(uint8_t bus, uint32_t speed_hz, uint8_t mode, uint8_t bit_order) {
  if (bus != 0u || speed_hz == 0u || speed_hz > 8000000ul || mode > 3u || bit_order > 1u) return HMCP_ERR_INVALID_ARG;
  SPI.begin(); spi_speed_hz = speed_hz; spi_mode = mode; spi_bit_order = bit_order; return HMCP_OK;
}

static hmcp_status_t uno_spi_transfer(uint8_t bus, const uint8_t *tx_data, uint8_t *rx_data, uint16_t len) {
  if (bus != 0u || (!tx_data && len) || (!rx_data && len)) return HMCP_ERR_INVALID_ARG;
  SPI.beginTransaction(SPISettings(spi_speed_hz, spi_bit_order == 0u ? MSBFIRST : LSBFIRST, spi_mode));
  for (uint16_t i = 0; i < len; ++i) rx_data[i] = SPI.transfer(tx_data[i]);
  SPI.endTransaction(); return HMCP_OK;
}

static void handle_pkt() {
  hmcp_packet_t p;
  uint8_t body[HMCP_MAX_PAYLOAD + 1];
  uint16_t body_len = 0;
  hmcp_status_t st = hmcp_parse(rx, pos, &p);
  if (st != HMCP_OK) return;
  st = hmcp_dispatch(&p, body + 1, &body_len);
  body[0] = (uint8_t)st;
  size_t n = hmcp_encode(HMCP_FLAG_RESPONSE, p.seq, p.cmd, body, body_len + 1, tx, sizeof(tx));
  if (n) Serial.write(tx, n);
}

static void service_timers() {
  uint32_t now = millis();
  for (uint8_t i = 0; i < HMCP_UNO_TIMER_COUNT; ++i) {
    if (!timers[i].active || (int32_t)(now - timers[i].deadline_ms) < 0)
      continue;
    if (timers[i].periodic)
      timers[i].deadline_ms += timers[i].period_ms;
    else
      timers[i].active = 0u;
    noInterrupts();
    hmcp_event_emit_timer(i, now);
    interrupts();
  }
}

static void flush_events() {
  hmcp_event_t event;
  uint8_t have;
  noInterrupts();
  have = hmcp_event_pop(&event);
  interrupts();
  if (!have) return;
  size_t n = hmcp_encode(HMCP_FLAG_EVENT, 0u, event.cmd, event.payload, event.len, tx, sizeof(tx));
  if (n) Serial.write(tx, n);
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

  /* UART0 is the active HMCP transport and cannot be used concurrently for
   * generic UART commands on this target. */
  hmcp_hal_claim_resource(HMCP_RESOURCE_UART, 0u, HMCP_RESOURCE_CLAIM_EXCLUSIVE);

  hmcp_gpio_hal_t gpio = { uno_gpio_config, uno_gpio_write, uno_gpio_read };
  hmcp_hal_register_gpio(&gpio);
  hmcp_adc_hal_t adc = { uno_adc_read };
  hmcp_hal_register_adc(&adc);
  hmcp_pwm_hal_t pwm = { uno_pwm_write };
  hmcp_hal_register_pwm(&pwm);
  hmcp_timer_hal_t timer = { uno_timer_start, uno_timer_stop };
  hmcp_hal_register_timer(&timer);
  hmcp_interrupt_hal_t interrupt_hal = { uno_gpio_watch, uno_gpio_unwatch };
  hmcp_hal_register_interrupt(&interrupt_hal);
  hmcp_i2c_hal_t i2c = { uno_i2c_init, uno_i2c_write, uno_i2c_read, uno_i2c_write_read };
  hmcp_hal_register_i2c(&i2c);
  hmcp_spi_hal_t spi = { uno_spi_init, uno_spi_transfer };
  hmcp_hal_register_spi(&spi);
}

void loop() {
  while (Serial.available()) {
    uint8_t b = (uint8_t)Serial.read();
    if (pos == 0 && b != HMCP_MAGIC) continue;
    rx[pos++] = b;
    if (pos >= HMCP_HEADER_SIZE) {
      uint16_t len = (uint16_t)rx[6] | ((uint16_t)rx[7] << 8);
      size_t total = HMCP_HEADER_SIZE + len + HMCP_CRC_SIZE;
      if (len > HMCP_MAX_PAYLOAD || total > sizeof(rx)) { pos = 0; continue; }
      if (pos == total) { handle_pkt(); pos = 0; }
    }
  }
  service_timers();
  flush_events();
}
