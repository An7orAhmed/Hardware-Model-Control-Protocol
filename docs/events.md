# HMCP Events and Reactive Control

HMCP supports asynchronous event frames so devices can report hardware changes without host polling.

## Event framing

Normal request packets use flags `0x00`. Responses use `HMCP_FLAG_RESPONSE` (`0x01`). Asynchronous events use `HMCP_FLAG_EVENT` (`0x02`) and sequence ID `0`.

The MCU queues events and transmits them from normal firmware context. Interrupt service routines should enqueue compact events only; they should not perform transport writes.

## Event queue

`hmcp-core` includes a fixed-size, heap-free queue in `hmcp_event.c`.

Defaults:

| Setting | Default |
| --- | ---: |
| `HMCP_EVENT_QUEUE_SIZE` | 8 entries |
| `HMCP_EVENT_MAX_PAYLOAD` | 16 bytes |

Both may be overridden at compile time. `hmcp_event_push()` returns `HMCP_ERR_BUSY` when the queue is full.

## Timer events

Commands:

| Command | Payload |
| --- | --- |
| `TIMER_START` (`0x0601`) | `timer_id:u8, period_ms:u32, periodic:u8` |
| `TIMER_STOP` (`0x0602`) | `timer_id:u8` |

Timer event:

| Event | Payload |
| --- | --- |
| `EVENT_TIMER` (`0x0B80`) | `timer_id:u8, timestamp_ms:u32` |

The Arduino Uno reference firmware exposes four software timers (`0..3`) scheduled from `millis()`. They are intended for agent automation and non-real-time scheduling, not cycle-accurate waveform generation.

## GPIO edge events

Commands:

| Command | Payload |
| --- | --- |
| `GPIO_WATCH` (`0x0B01`) | `pin:u8, edge:u8` |
| `GPIO_UNWATCH` (`0x0B02`) | `pin:u8` |

Edge values:

| Value | Meaning |
| ---: | --- |
| 1 | rising |
| 2 | falling |
| 3 | change |

GPIO event:

| Event | Payload |
| --- | --- |
| `EVENT_GPIO_EDGE` (`0x0B81`) | `pin:u8, value:u8, timestamp_ms:u32` |

The Arduino Uno reference adapter supports external interrupt pins D2 and D3.

## Gateway behavior

The Python gateway treats event frames independently from command responses. If an event arrives while a request is waiting for its response, the event is queued and the response wait continues.

Typed client methods:

```python
await client.timer_start(0, 1000, periodic=True)
await client.gpio_watch(2, edge=3)
event = await client.next_event(timeout=5.0)
```

MCP tools:

- `timer_start`
- `timer_stop`
- `gpio_watch`
- `gpio_unwatch`
- `hmcp_next_event`

The gateway keeps up to 64 decoded events in memory. If that queue fills, the oldest queued event is dropped before a new event is stored.

## Timing expectations

HMCP events are asynchronous notifications, not a hard-real-time control plane. Timestamp generation belongs to the platform HAL and may use a millisecond system tick, hardware counter, or another platform clock. Deterministic high-rate behavior should run locally on the MCU and report summarized events or streams to the host.
