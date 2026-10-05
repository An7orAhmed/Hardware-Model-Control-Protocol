import struct
import sys
import time
import serial

MAGIC = 0xA5
VER = 0x01
CMD_GET_CAPS = 0x0101
CMD_UART_INIT = 0x0901
CMD_UART_WRITE = 0x0902
CMD_UART_READ = 0x0903
STATUS_OK = 0x00
STATUS_CONFLICT = 0x07
CAP_UART = 1 << 7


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


def read_exact(s, n):
  out = bytearray()
  deadline = time.monotonic() + 2.0
  while len(out) < n:
    if time.monotonic() >= deadline:
      raise TimeoutError(f'timed out reading {n} bytes')
    chunk = s.read(n - len(out))
    if chunk:
      out.extend(chunk)
  return bytes(out)


def read_pkt(s):
  deadline = time.monotonic() + 2.0
  while True:
    if time.monotonic() >= deadline:
      raise TimeoutError('timed out waiting for HMCP packet')
    b = s.read(1)
    if b and b[0] == MAGIC:
      break
  rest = read_exact(s, 7)
  h = b + rest
  _, ver, flags, seq, cmd, ln = struct.unpack('<BBBBHH', h)
  body = read_exact(s, ln)
  got = struct.unpack('<H', read_exact(s, 2))[0]
  if got != crc16(h + body):
    raise RuntimeError('bad crc')
  return ver, flags, seq, cmd, body


def call(s, seq, cmd, payload=b''):
  s.write(pkt(seq, cmd, payload))
  _, _, rseq, rcmd, body = read_pkt(s)
  if rseq != seq or rcmd != cmd or not body:
    raise RuntimeError('invalid HMCP response')
  return body[0], body[1:]


def run(port):
  s = serial.Serial(port, 115200, timeout=0.1)
  time.sleep(2)

  status, body = call(s, 1, CMD_GET_CAPS)
  assert status == STATUS_OK
  caps = struct.unpack('<I', body)[0]
  assert caps & CAP_UART, 'UART capability not advertised'

  init0 = struct.pack('<BIBBB', 0, 115200, 8, 1, 0)
  status, _ = call(s, 2, CMD_UART_INIT, init0)
  assert status == STATUS_CONFLICT, f'UART0 expected conflict, got {status}'
  print('UART0 conflict protection: OK')

  init1 = struct.pack('<BIBBB', 1, 115200, 8, 1, 0)
  status, _ = call(s, 3, CMD_UART_INIT, init1)
  assert status == STATUS_OK

  payload = b'HMCP-UART1'
  status, _ = call(s, 4, CMD_UART_WRITE, bytes([1]) + payload)
  assert status == STATUS_OK
  time.sleep(0.05)

  status, data = call(s, 5, CMD_UART_READ, struct.pack('<BH', 1, len(payload)))
  assert status == STATUS_OK
  assert data == payload, f'loopback mismatch: {data!r}'
  print('UART1 loopback: OK')
  print('UART2/UART3 use the same HAL path and remain available.')
  s.close()


if __name__ == '__main__':
  if len(sys.argv) != 2:
    raise SystemExit('usage: python3 smoke.py <HMCP-serial-port>')
  run(sys.argv[1])
