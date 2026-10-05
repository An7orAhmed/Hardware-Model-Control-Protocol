import struct
import sys
import time
import serial

MAGIC = 0xA5
VER = 0x01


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


def run(port):
  s = serial.Serial(port, 115200, timeout=2)
  time.sleep(2)
  cmds = [(1, 0x0001, 'PING'), (2, 0x0100, 'GET_DEVICE'), (3, 0x0101, 'GET_CAPS')]
  for seq, cmd, name in cmds:
    s.write(pkt(seq, cmd))
    r = read_pkt(s)
    body = r[4]
    st = body[0] if body else None
    print(name, 'status=', st, 'payload=', body[1:].hex())
  s.close()


if __name__ == '__main__':
  if len(sys.argv) != 2:
    raise SystemExit('usage: python3 smoke.py <serial-port>')
  run(sys.argv[1])
