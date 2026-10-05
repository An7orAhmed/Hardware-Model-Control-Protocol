#ifndef HMCP_H
#define HMCP_H

#include <stddef.h>
#include <stdint.h>

#define HMCP_MAGIC 0xA5u
#define HMCP_VERSION 0x01u
#define HMCP_HEADER_SIZE 8u
#define HMCP_CRC_SIZE 2u
#define HMCP_MAX_PAYLOAD 256u
#define HMCP_PIN_NONE 0xFFFFu

#define HMCP_FLAG_RESPONSE 0x01u
#define HMCP_FLAG_EVENT 0x02u

typedef enum {
  HMCP_OK = 0x00,
  HMCP_ERR_BAD_PACKET = 0x01,
  HMCP_ERR_BAD_CRC = 0x02,
  HMCP_ERR_UNSUPPORTED = 0x03,
  HMCP_ERR_INVALID_ARG = 0x04,
  HMCP_ERR_BUSY = 0x05,
  HMCP_ERR_INTERNAL = 0x06,
  HMCP_ERR_CONFLICT = 0x07
} hmcp_status_t;

typedef enum {
  HMCP_CAP_GPIO = 1ul << 0,
  HMCP_CAP_ADC = 1ul << 1,
  HMCP_CAP_DAC = 1ul << 2,
  HMCP_CAP_PWM = 1ul << 3,
  HMCP_CAP_TIMER = 1ul << 4,
  HMCP_CAP_I2C = 1ul << 5,
  HMCP_CAP_SPI = 1ul << 6,
  HMCP_CAP_UART = 1ul << 7,
  HMCP_CAP_CAN = 1ul << 8,
  HMCP_CAP_DMA = 1ul << 9,
  HMCP_CAP_USB = 1ul << 10,
  HMCP_CAP_STORAGE = 1ul << 11,
  HMCP_CAP_RTC = 1ul << 12,
  HMCP_CAP_BLE = 1ul << 13,
  HMCP_CAP_WIFI = 1ul << 14,
  HMCP_CAP_ETHERNET = 1ul << 15,
  HMCP_CAP_INTERRUPT = 1ul << 16,
  HMCP_CAP_STREAM = 1ul << 17,
  HMCP_CAP_MEMORY = 1ul << 18,
  HMCP_CAP_CLOCK = 1ul << 19,
  HMCP_CAP_POWER = 1ul << 20,
  HMCP_CAP_DEBUG = 1ul << 21,
  HMCP_CAP_FW_UPDATE = 1ul << 22,
  HMCP_CAP_DEVICE_SPECIFIC = 1ul << 23
} hmcp_cap_t;

typedef enum {
  HMCP_PIN_CAP_DIGITAL_IN = 1ul << 0,
  HMCP_PIN_CAP_DIGITAL_OUT = 1ul << 1,
  HMCP_PIN_CAP_ADC = 1ul << 2,
  HMCP_PIN_CAP_DAC = 1ul << 3,
  HMCP_PIN_CAP_PWM = 1ul << 4,
  HMCP_PIN_CAP_I2C = 1ul << 5,
  HMCP_PIN_CAP_SPI = 1ul << 6,
  HMCP_PIN_CAP_UART = 1ul << 7,
  HMCP_PIN_CAP_INTERRUPT = 1ul << 8
} hmcp_pin_cap_t;

typedef enum {
  HMCP_BUS_I2C = 1,
  HMCP_BUS_SPI = 2,
  HMCP_BUS_UART = 3,
  HMCP_BUS_CAN = 4
} hmcp_bus_type_t;

typedef enum {
  HMCP_UART_PARITY_NONE = 0,
  HMCP_UART_PARITY_EVEN = 1,
  HMCP_UART_PARITY_ODD = 2
} hmcp_uart_parity_t;

typedef enum {
  HMCP_CMD_PING = 0x0001,
  HMCP_CMD_GET_DEVICE = 0x0100,
  HMCP_CMD_GET_CAPS = 0x0101,
  HMCP_CMD_GET_DESCRIPTOR = 0x0102,
  HMCP_CMD_GET_PIN_INFO = 0x0103,
  HMCP_CMD_GET_BUS_INFO = 0x0104,
  HMCP_CMD_GPIO_CONFIG = 0x0201,
  HMCP_CMD_GPIO_WRITE = 0x0202,
  HMCP_CMD_GPIO_READ = 0x0203,
  HMCP_CMD_ADC_READ = 0x0301,
  HMCP_CMD_PWM_WRITE = 0x0501,
  HMCP_CMD_TIMER_START = 0x0601,
  HMCP_CMD_TIMER_STOP = 0x0602,
  HMCP_CMD_I2C_INIT = 0x0701,
  HMCP_CMD_I2C_WRITE = 0x0702,
  HMCP_CMD_I2C_READ = 0x0703,
  HMCP_CMD_I2C_WRITE_READ = 0x0704,
  HMCP_CMD_SPI_INIT = 0x0801,
  HMCP_CMD_SPI_TRANSFER = 0x0802,
  HMCP_CMD_UART_INIT = 0x0901,
  HMCP_CMD_UART_WRITE = 0x0902,
  HMCP_CMD_UART_READ = 0x0903,
  HMCP_CMD_GPIO_WATCH = 0x0B01,
  HMCP_CMD_GPIO_UNWATCH = 0x0B02,
  HMCP_EVENT_TIMER = 0x0B80,
  HMCP_EVENT_GPIO_EDGE = 0x0B81
} hmcp_cmd_t;

typedef struct {
  uint8_t version;
  uint8_t flags;
  uint8_t seq;
  uint16_t cmd;
  uint16_t len;
  const uint8_t *payload;
} hmcp_packet_t;

typedef struct {
  uint16_t vendor;
  uint16_t family;
  uint16_t device;
  uint16_t fw_version;
  uint32_t caps;
} hmcp_device_t;

typedef hmcp_status_t (*hmcp_handler_t)(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len);

uint16_t hmcp_crc16(const uint8_t *data, size_t len);
hmcp_status_t hmcp_parse(const uint8_t *data, size_t len, hmcp_packet_t *pkt);
size_t hmcp_encode(uint8_t flags, uint8_t seq, uint16_t cmd, const uint8_t *payload, uint16_t len, uint8_t *out, size_t out_cap);
hmcp_status_t hmcp_dispatch(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len);
void hmcp_set_device(const hmcp_device_t *dev);
void hmcp_set_handler(hmcp_handler_t handler);
void hmcp_add_capabilities(uint32_t caps);
void hmcp_remove_capabilities(uint32_t caps);
uint32_t hmcp_get_capabilities(void);

#endif
