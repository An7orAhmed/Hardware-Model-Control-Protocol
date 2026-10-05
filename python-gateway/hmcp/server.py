from __future__ import annotations

from collections.abc import AsyncIterator
from contextlib import asynccontextmanager
from dataclasses import asdict, dataclass

from mcp.server import MCPServer
from mcp.server.mcpserver import Context

from .client import HMCPClient
from .transport import SerialTransport


@dataclass(slots=True)
class GatewayConfig:
  port: str
  baud: int = 115200
  timeout: float = 2.0


@dataclass(slots=True)
class GatewayState:
  client: HMCPClient


config: GatewayConfig | None = None


@asynccontextmanager
async def lifespan(server: MCPServer) -> AsyncIterator[GatewayState]:
  if config is None:
    raise RuntimeError("gateway config was not set")

  transport = SerialTransport(config.port, config.baud, config.timeout)
  client = HMCPClient(transport, config.timeout)
  await client.open()

  try:
    await client.discover()
    yield GatewayState(client)
  finally:
    await client.close()


mcp = MCPServer("HMCP Hardware Gateway", lifespan=lifespan)


def _client(ctx: Context[GatewayState]) -> HMCPClient:
  return ctx.request_context.lifespan_context.client


@mcp.tool()
async def hmcp_ping(ctx: Context[GatewayState]) -> dict:
  """Check whether the connected HMCP device is responding."""
  ok = await _client(ctx).ping()
  return {"ok": ok}


@mcp.tool()
async def hmcp_get_device(ctx: Context[GatewayState]) -> dict:
  """Return vendor, family, device, firmware version, and capability bitmap."""
  dev = await _client(ctx).get_device()
  return asdict(dev)


@mcp.tool()
async def hmcp_get_capabilities(ctx: Context[GatewayState]) -> dict:
  """Return the current raw HMCP capability bitmap discovered from the device."""
  client = _client(ctx)
  if client.device is None:
    await client.get_device()
  return {"caps": client.device.caps if client.device else 0}


@mcp.tool()
async def hmcp_raw_call(cmd: int, payload_hex: str = "", ctx: Context[GatewayState] | None = None) -> dict:
  """Send one raw HMCP command. Payload is hexadecimal bytes such as 0102FF."""
  if ctx is None:
    raise RuntimeError("MCP context unavailable")
  if cmd < 0 or cmd > 0xFFFF:
    raise ValueError("cmd must be in range 0..65535")
  try:
    payload = bytes.fromhex(payload_hex)
  except ValueError as e:
    raise ValueError("payload_hex must contain valid hexadecimal bytes") from e
  body = await _client(ctx).raw(cmd, payload)
  return {"cmd": cmd, "payload_hex": body.hex().upper(), "length": len(body)}
