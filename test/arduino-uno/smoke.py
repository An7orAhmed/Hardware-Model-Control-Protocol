import struct
import sys
import time
import serial

MAGIC = 0xA5
VER = 0x01

CMD_PING = 0x0001
CMD_GET_DEVICE = 0x0100
CMD_GET_CAPS = 0x0101
CMD_GPIO_CONFIG = 0x0201
CMD_GPIO_WRITE = 0x0202
CMD_GPIO_READ = 0x0203


def crc16(data):
  crc = 0xFFFF
  for b in data:
    crc ^= b << 8
    for _ in range(8):
      crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
  return crc


def pkt(seq, cmd, payload=b''):
  h = struct.pack('<BBBBHH', MAGIC, VER, 0, seq, cmd, len(payload))
  c = crc16(h + payload)
  return h + payload + struct.pack('<H', c)


def read_pkt(s):
  while True:
    b = s.read(1)
    if b and b[0] == MAGIC:
      break
  rest = s.read(7)
  h = b + rest
  _, ver, flags, seq, cmd, ln = struct.unpack('<BBBBHH', h)
  body = s.read(ln)
  got = struct.unpack('<H', s.read(2))[0]
  calc = crc16(h + body)
  if got != calc:
    raise RuntimeError('bad crc')
  return ver, flags, seq, cmd, body


def call(s, seq, cmd, payload=b'', name='HMCP'):
  s.write(pkt(seq, cmd, payload))
  r = read_pkt(s)
  body = r[4]
  if not body:
    raise RuntimeError(f'{name}: response has no status')
  status = body[0]
  payload = body[1:]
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
  if len(caps) != 4 or not (struct.unpack('<I', caps)[0] & 0x00000001):
    raise RuntimeError('GPIO capability was not advertised')

  # Arduino Uno D13 / built-in LED: output, no pull.
  call(s, 4, CMD_GPIO_CONFIG, bytes([13, 1, 0]), 'GPIO_CONFIG D13 OUTPUT')
  call(s, 5, CMD_GPIO_WRITE, bytes([13, 1]), 'GPIO_WRITE D13 HIGH')
  value = call(s, 6, CMD_GPIO_READ, bytes([13]), 'GPIO_READ D13')
  if value != b'\x01':
    raise RuntimeError(f'expected D13 HIGH, got {value.hex()}')
  call(s, 7, CMD_GPIO_WRITE, bytes([13, 0]), 'GPIO_WRITE D13 LOW')
  value = call(s, 8, CMD_GPIO_READ, bytes([13]), 'GPIO_READ D13')
  if value != b'\x00':
    raise RuntimeError(f'expected D13 LOW, got {value.hex()}')

  print('HMCP Arduino Uno smoke test passed')
  s.close()


if __name__ == '__main__':
  if len(sys.argv) != 2:
    raise SystemExit('usage: python3 smoke.py <serial-port>')
  run(sys.argv[1])
