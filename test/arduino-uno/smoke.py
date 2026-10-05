import struct
import sys
import time
import serial

MAGIC = 0xA5
VER = 0x01
FLAG_EVENT = 0x02

CMD_PING = 0x0001
CMD_GET_DEVICE = 0x0100
CMD_GET_CAPS = 0x0101
CMD_GPIO_CONFIG = 0x0201
CMD_GPIO_WRITE = 0x0202
CMD_GPIO_READ = 0x0203
CMD_ADC_READ = 0x0301
CMD_PWM_WRITE = 0x0501
CMD_TIMER_START = 0x0601
CMD_TIMER_STOP = 0x0602
CMD_GPIO_WATCH = 0x0B01
CMD_GPIO_UNWATCH = 0x0B02
EVENT_TIMER = 0x0B80

CAP_GPIO = 1 << 0
CAP_ADC = 1 << 1
CAP_PWM = 1 << 3
CAP_TIMER = 1 << 4
CAP_INTERRUPT = 1 << 16


def crc16(data):
  crc = 0xFFFF
  for b in data:
    crc ^= b << 8
    for _ in range(8):
      crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
  return crc


def pkt(seq, cmd, payload=b''):
  h = struct.pack('<BBBBHH', MAGIC, VER, 0, seq, cmd, len(payload))
  return h + payload + struct.pack('<H', crc16(h + payload))


def read_pkt(s):
  while True:
    b = s.read(1)
    if b and b[0] == MAGIC:
      break
  h = b + s.read(7)
  _, ver, flags, seq, cmd, ln = struct.unpack('<BBBBHH', h)
  body = s.read(ln)
  got = struct.unpack('<H', s.read(2))[0]
  if got != crc16(h + body):
    raise RuntimeError('bad crc')
  return ver, flags, seq, cmd, body


def call(s, seq, cmd, payload=b'', name='HMCP'):
  s.write(pkt(seq, cmd, payload))
  while True:
    _, flags, rseq, rcmd, body = read_pkt(s)
    if flags & FLAG_EVENT:
      print('async event while waiting:', hex(rcmd), body.hex())
      continue
    if rseq != seq or rcmd != cmd:
      raise RuntimeError(f'{name}: unexpected response seq/cmd')
    break
  if not body:
    raise RuntimeError(f'{name}: response has no status')
  status, payload = body[0], body[1:]
  print(name, 'status=', status, 'payload=', payload.hex())
  if status != 0:
    raise RuntimeError(f'{name}: HMCP status {status}')
  return payload


def run(port):
  s = serial.Serial(port, 115200, timeout=2)
  time.sleep(2)

  call(s, 1, CMD_PING, name='PING')
  call(s, 2, CMD_GET_DEVICE, name='GET_DEVICE')
  caps = call(s, 3, CMD_GET_CAPS, name='GET_CAPS')
  if len(caps) != 4:
    raise RuntimeError('invalid capability payload')
  bitmap = struct.unpack('<I', caps)[0]
  required = CAP_GPIO | CAP_ADC | CAP_PWM | CAP_TIMER | CAP_INTERRUPT
  if bitmap & required != required:
    raise RuntimeError(f'expected GPIO+ADC+PWM+TIMER+INTERRUPT capabilities, got 0x{bitmap:08X}')

  call(s, 4, CMD_GPIO_CONFIG, bytes([13, 1, 0]), 'GPIO_CONFIG D13 OUTPUT')
  call(s, 5, CMD_GPIO_WRITE, bytes([13, 1]), 'GPIO_WRITE D13 HIGH')
  if call(s, 6, CMD_GPIO_READ, bytes([13]), 'GPIO_READ D13') != b'\x01':
    raise RuntimeError('expected D13 HIGH')
  call(s, 7, CMD_GPIO_WRITE, bytes([13, 0]), 'GPIO_WRITE D13 LOW')
  if call(s, 8, CMD_GPIO_READ, bytes([13]), 'GPIO_READ D13') != b'\x00':
    raise RuntimeError('expected D13 LOW')

  adc = call(s, 9, CMD_ADC_READ, bytes([0]), 'ADC_READ A0')
  adc_value = struct.unpack('<H', adc)[0]
  if adc_value > 1023:
    raise RuntimeError(f'Uno ADC value out of range: {adc_value}')
  print('A0 raw ADC =', adc_value)

  call(s, 10, CMD_PWM_WRITE, struct.pack('<BHH', 9, 128, 255), 'PWM_WRITE D9 128/255')
  call(s, 11, CMD_PWM_WRITE, struct.pack('<BHH', 9, 0, 255), 'PWM_WRITE D9 OFF')

  # Verify a one-shot timer produces an asynchronous event frame.
  call(s, 12, CMD_TIMER_START, struct.pack('<BIB', 0, 100, 0), 'TIMER_START #0 100ms')
  _, flags, _, cmd, body = read_pkt(s)
  if not (flags & FLAG_EVENT) or cmd != EVENT_TIMER or len(body) != 5 or body[0] != 0:
    raise RuntimeError(f'expected TIMER event, got flags={flags:#x} cmd={cmd:#x} body={body.hex()}')
  print('TIMER_EVENT timestamp_ms=', struct.unpack_from('<I', body, 1)[0])

  # D2 and D3 are the Uno external-interrupt pins. Subscription itself is testable without external wiring.
  call(s, 13, CMD_GPIO_WATCH, bytes([2, 3]), 'GPIO_WATCH D2 CHANGE')
  call(s, 14, CMD_GPIO_UNWATCH, bytes([2]), 'GPIO_UNWATCH D2')

  print('HMCP Arduino Uno smoke test passed')
  s.close()


if __name__ == '__main__':
  if len(sys.argv) != 2:
    raise SystemExit('usage: python3 smoke.py <serial-port>')
  run(sys.argv[1])
