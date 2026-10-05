#include "hmcp_descriptor.h"

static uint16_t rd16(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static void wr16(uint8_t *p, uint16_t v) {
  p[0] = (uint8_t)(v & 0xffu);
  p[1] = (uint8_t)(v >> 8);
}

static void wr32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v & 0xffu);
  p[1] = (uint8_t)((v >> 8) & 0xffu);
  p[2] = (uint8_t)((v >> 16) & 0xffu);
  p[3] = (uint8_t)((v >> 24) & 0xffu);
}

hmcp_status_t hmcp_descriptor_handle(const hmcp_descriptor_t *desc, const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len) {
  uint16_t id;
  uint8_t i;

  if (!desc || !req || !out || !out_len)
    return HMCP_ERR_INVALID_ARG;

  if (req->cmd == HMCP_CMD_GET_DESCRIPTOR) {
    if (req->len != 0)
      return HMCP_ERR_INVALID_ARG;

    wr16(out + 0, desc->vendor);
    wr16(out + 2, desc->family);
    wr16(out + 4, desc->device);
    wr16(out + 6, desc->board);
    wr16(out + 8, desc->pin_count);
    out[10] = desc->adc_channels;
    out[11] = desc->pwm_channels;
    out[12] = desc->i2c_count;
    out[13] = desc->spi_count;
    out[14] = desc->uart_count;
    out[15] = desc->bus_count;
    *out_len = 16;
    return HMCP_OK;
  }

  if (req->cmd == HMCP_CMD_GET_PIN_INFO) {
    if (req->len != 2 || !desc->pins)
      return HMCP_ERR_INVALID_ARG;

    id = rd16(req->payload);
    for (i = 0; i < desc->pin_count; i++) {
      if (desc->pins[i].id != id)
        continue;

      wr16(out + 0, desc->pins[i].id);
      wr32(out + 2, desc->pins[i].caps);
      out[6] = desc->pins[i].adc_channel;
      out[7] = desc->pins[i].pwm_channel;
      *out_len = 8;
      return HMCP_OK;
    }

    return HMCP_ERR_INVALID_ARG;
  }

  if (req->cmd == HMCP_CMD_GET_BUS_INFO) {
    if (req->len != 2 || !desc->buses)
      return HMCP_ERR_INVALID_ARG;

    for (i = 0; i < desc->bus_count; i++) {
      if (desc->buses[i].type != req->payload[0] || desc->buses[i].index != req->payload[1])
        continue;

      out[0] = desc->buses[i].type;
      out[1] = desc->buses[i].index;
      wr32(out + 2, desc->buses[i].max_speed_hz);
      wr16(out + 6, desc->buses[i].pin_a);
      wr16(out + 8, desc->buses[i].pin_b);
      wr16(out + 10, desc->buses[i].pin_c);
      wr16(out + 12, desc->buses[i].pin_d);
      *out_len = 14;
      return HMCP_OK;
    }

    return HMCP_ERR_INVALID_ARG;
  }

  return HMCP_ERR_UNSUPPORTED;
}
