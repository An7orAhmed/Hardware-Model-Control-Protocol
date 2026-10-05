#include "hmcp.h"
#include "hmcp_hal.h"
#include <string.h>

static hmcp_device_t dev;
static hmcp_handler_t ext_handler;

static uint16_t rd16(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static void wr16(uint8_t *p, uint16_t v) {
  p[0] = (uint8_t)(v & 0xffu);
  p[1] = (uint8_t)(v >> 8);
}

uint16_t hmcp_crc16(const uint8_t *data, size_t len) {
  uint16_t crc = 0xffffu;
  size_t i;
  uint8_t j;

  for (i = 0; i < len; i++) {
    crc ^= (uint16_t)data[i] << 8;
    for (j = 0; j < 8; j++) {
      crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u) : (uint16_t)(crc << 1);
    }
  }

  return crc;
}

hmcp_status_t hmcp_parse(const uint8_t *data, size_t len, hmcp_packet_t *pkt) {
  uint16_t plen;
  uint16_t got;
  uint16_t calc;

  if (!data || !pkt || len < HMCP_HEADER_SIZE + HMCP_CRC_SIZE)
    return HMCP_ERR_BAD_PACKET;

  if (data[0] != HMCP_MAGIC)
    return HMCP_ERR_BAD_PACKET;

  plen = rd16(data + 6);
  if (plen > HMCP_MAX_PAYLOAD || len != HMCP_HEADER_SIZE + plen + HMCP_CRC_SIZE)
    return HMCP_ERR_BAD_PACKET;

  got = rd16(data + HMCP_HEADER_SIZE + plen);
  calc = hmcp_crc16(data, HMCP_HEADER_SIZE + plen);
  if (got != calc)
    return HMCP_ERR_BAD_CRC;

  pkt->version = data[1];
  pkt->flags = data[2];
  pkt->seq = data[3];
  pkt->cmd = rd16(data + 4);
  pkt->len = plen;
  pkt->payload = data + HMCP_HEADER_SIZE;

  if (pkt->version != HMCP_VERSION)
    return HMCP_ERR_UNSUPPORTED;

  return HMCP_OK;
}

size_t hmcp_encode(uint8_t flags, uint8_t seq, uint16_t cmd, const uint8_t *payload, uint16_t len, uint8_t *out, size_t out_cap) {
  uint16_t crc;
  size_t total = HMCP_HEADER_SIZE + len + HMCP_CRC_SIZE;

  if (!out || len > HMCP_MAX_PAYLOAD || out_cap < total)
    return 0;

  out[0] = HMCP_MAGIC;
  out[1] = HMCP_VERSION;
  out[2] = flags;
  out[3] = seq;
  wr16(out + 4, cmd);
  wr16(out + 6, len);

  if (len && payload)
    memcpy(out + HMCP_HEADER_SIZE, payload, len);

  crc = hmcp_crc16(out, HMCP_HEADER_SIZE + len);
  wr16(out + HMCP_HEADER_SIZE + len, crc);
  return total;
}

void hmcp_set_device(const hmcp_device_t *d) {
  if (d)
    dev = *d;
}

void hmcp_set_handler(hmcp_handler_t handler) {
  ext_handler = handler;
}

void hmcp_add_capabilities(uint32_t caps) {
  dev.caps |= caps;
}

void hmcp_remove_capabilities(uint32_t caps) {
  dev.caps &= ~caps;
}

uint32_t hmcp_get_capabilities(void) {
  return dev.caps;
}

hmcp_status_t hmcp_dispatch(const hmcp_packet_t *req, uint8_t *out, uint16_t *out_len) {
  hmcp_status_t st;

  if (!req || !out || !out_len)
    return HMCP_ERR_INVALID_ARG;

  if (req->cmd == HMCP_CMD_PING) {
    *out_len = 0;
    return HMCP_OK;
  }

  if (req->cmd == HMCP_CMD_GET_DEVICE) {
    out[0] = (uint8_t)(dev.vendor & 0xffu);
    out[1] = (uint8_t)(dev.vendor >> 8);
    out[2] = (uint8_t)(dev.family & 0xffu);
    out[3] = (uint8_t)(dev.family >> 8);
    out[4] = (uint8_t)(dev.device & 0xffu);
    out[5] = (uint8_t)(dev.device >> 8);
    out[6] = (uint8_t)(dev.fw_version & 0xffu);
    out[7] = (uint8_t)(dev.fw_version >> 8);
    *out_len = 8;
    return HMCP_OK;
  }

  if (req->cmd == HMCP_CMD_GET_CAPS) {
    out[0] = (uint8_t)(dev.caps & 0xffu);
    out[1] = (uint8_t)((dev.caps >> 8) & 0xffu);
    out[2] = (uint8_t)((dev.caps >> 16) & 0xffu);
    out[3] = (uint8_t)((dev.caps >> 24) & 0xffu);
    *out_len = 4;
    return HMCP_OK;
  }

  st = hmcp_hal_dispatch(req, out, out_len);
  if (st != HMCP_ERR_UNSUPPORTED)
    return st;

  if (ext_handler)
    return ext_handler(req, out, out_len);

  return HMCP_ERR_UNSUPPORTED;
}
