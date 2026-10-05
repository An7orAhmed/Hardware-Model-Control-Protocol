#ifndef HMCP_EVENT_H
#define HMCP_EVENT_H

#include "hmcp.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef HMCP_EVENT_QUEUE_SIZE
#define HMCP_EVENT_QUEUE_SIZE 8u
#endif

#ifndef HMCP_EVENT_MAX_PAYLOAD
#define HMCP_EVENT_MAX_PAYLOAD 16u
#endif

typedef struct {
  uint16_t cmd;
  uint8_t len;
  uint8_t payload[HMCP_EVENT_MAX_PAYLOAD];
} hmcp_event_t;

hmcp_status_t hmcp_event_push(uint16_t cmd, const uint8_t *payload, uint8_t len);
uint8_t hmcp_event_pop(hmcp_event_t *event);
uint8_t hmcp_event_pending(void);
hmcp_status_t hmcp_event_emit_timer(uint8_t timer_id, uint32_t timestamp_ms);
hmcp_status_t hmcp_event_emit_gpio(uint8_t pin, uint8_t value, uint32_t timestamp_ms);

#ifdef __cplusplus
}
#endif

#endif
