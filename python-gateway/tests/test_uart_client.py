import asyncio
import struct

from hmcp.capabilities import Capability
from hmcp.client import CMD_UART_INIT, CMD_UART_READ, CMD_UART_WRITE, DeviceInfo, HMCPClient


class CaptureClient(HMCPClient):
  def __init__(self):
    super().__init__(transport=None)  # type: ignore[arg-type]
    self.device = DeviceInfo(1, 1, 1, 1, int(Capability.UART))
    self.calls = []
    self.read_result = b""

  async def request(self, cmd: int, payload: bytes = b"") -> bytes:
    self.calls.append((cmd, payload))
    if cmd == CMD_UART_READ:
      return self.read_result
    return b""


def test_uart_init_payload():
  client = CaptureClient()
  asyncio.run(client.uart_init(2, 115200, 8, 1, 0))
  assert client.calls == [(CMD_UART_INIT, struct.pack("<BIBBB", 2, 115200, 8, 1, 0))]


def test_uart_write_payload():
  client = CaptureClient()
  asyncio.run(client.uart_write(1, b"ABC"))
  assert client.calls == [(CMD_UART_WRITE, b"\x01ABC")]


def test_uart_read_payload_and_result():
  client = CaptureClient()
  client.read_result = b"OK"
  result = asyncio.run(client.uart_read(3, 16))
  assert result == b"OK"
  assert client.calls == [(CMD_UART_READ, struct.pack("<BH", 3, 16))]


def test_uart_rejects_invalid_format():
  client = CaptureClient()
  try:
    asyncio.run(client.uart_init(0, 9600, 8, 3, 0))
  except ValueError as exc:
    assert "stop_bits" in str(exc)
  else:
    raise AssertionError("expected invalid stop_bits to fail")
