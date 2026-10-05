from dataclasses import dataclass
import struct

MAGIC = 0xA5
VERSION = 0x01
MAX_PAYLOAD = 256
FLAG_RESPONSE = 0x01
FLAG_EVENT = 0x02
HDR = struct.Struct("<BBBBHH")


class ProtocolError(Exception):
  pass


@dataclass(slots=True)
class Packet:
  flags: int
  seq: int
  cmd: int
  payload: bytes = b""
  version: int = VERSION

  @property
  def is_event(self) -> bool:
    return bool(self.flags & FLAG_EVENT)

  @property
  def is_response(self) -> bool:
    return bool(self.flags & FLAG_RESPONSE)


def crc16(data: bytes) -> int:
  crc = 0xFFFF
  for b in data:
    crc ^= b << 8
    for _ in range(8):
      crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
  return crc


def encode(p: Packet) -> bytes:
  if len(p.payload) > MAX_PAYLOAD:
    raise ProtocolError("payload too large")
  h = HDR.pack(MAGIC, p.version, p.flags, p.seq, p.cmd, len(p.payload))
  body = h + p.payload
  return body + struct.pack("<H", crc16(body))


def decode(data: bytes) -> Packet:
  if len(data) < HDR.size + 2:
    raise ProtocolError("packet too short")
  magic, ver, flags, seq, cmd, ln = HDR.unpack_from(data)
  if magic != MAGIC:
    raise ProtocolError("bad magic")
  if ver != VERSION:
    raise ProtocolError("unsupported version")
  if ln > MAX_PAYLOAD or len(data) != HDR.size + ln + 2:
    raise ProtocolError("invalid length")
  got = struct.unpack_from("<H", data, HDR.size + ln)[0]
  if got != crc16(data[:-2]):
    raise ProtocolError("bad crc")
  return Packet(flags=flags, seq=seq, cmd=cmd, payload=data[HDR.size:HDR.size + ln], version=ver)
