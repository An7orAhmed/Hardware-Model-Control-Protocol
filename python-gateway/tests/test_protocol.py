from hmcp.protocol import Packet, decode, encode


def test_roundtrip():
  p = Packet(flags=0, seq=7, cmd=0x0202, payload=b"\x05\x01")
  raw = encode(p)
  out = decode(raw)
  assert out == p
