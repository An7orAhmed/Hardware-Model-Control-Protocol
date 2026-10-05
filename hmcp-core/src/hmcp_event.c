#include "hmcp_event.h"
#include <string.h>

static hmcp_event_t queue[HMCP_EVENT_QUEUE_SIZE];
static volatile uint8_t head;
static volatile uint8_t tail;

static void wr32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v & 0xffu);
  p[1] = (uint8_t)((v >> 8) & 0xffu);
  p[2] = (uint8_t)((v >> 16) & 0xffu);
  p[3] = (uint8_t)((v >> 24) & 0xffu);
}

hmcp_status_t hmcp_event_push(uint16_t cmd, const uint8_t *payload, uint8_t len) {
  uint8_t next;
  if (len > HMCP_EVENT_MAX_PAYLOAD || (len && !payload))
    return HMCP_ERR_INVALID_ARG;

  next = (uint8_t)((head + 1u) % HMCP_EVENT_QUEUE_SIZE);
  if (next == tail)
    return HMCP_ERR_BUSY;

  queue[head].cmd = cmd;
  queue[head].len = len;
  if (len)
    memcpy(queue[head].payload, payload, len);
  head = next;
  return HMCP_OK;
}

uint8_t hmcp_event_pop(hmcp_event_t *event) {
  if (!event || tail == head)
    return 0u;
  *event = queue[tail];
  tail = (uint8_t)((tail + 1u) % HMCP_EVENT_QUEUE_SIZE);
  return 1u;
}

uint8_t hmcp_event_pending(void) {
  return tail != head;
}

hmcp_status_t hmcp_event_emit_timer(uint8_t timer_id, uint32_t timestamp_ms) {
  uint8_t payload[5];
  payload[0] = timer_id;
  wr32(payload + 1, timestamp_ms);
  return hmcp_event_push(HMCP_EVENT_TIMER, payload, sizeof(payload));
}

hmcp_status_t hmcp_event_emit_gpio(uint8_t pin, uint8_t value, uint32_t timestamp_ms) {
  uint8_t payload[6];
  payload[0] = pin;
  payload[1] = value ? 1u : 0u;
  wr32(payload + 2, timestamp_ms);
  return hmcp_event_push(HMCP_EVENT_GPIO_EDGE, payload, sizeof(payload));
}
