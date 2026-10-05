from __future__ import annotations

from collections.abc import AsyncIterator
from contextlib import asynccontextmanager
from dataclasses import asdict, dataclass

from mcp.server import MCPServer
from mcp.server.mcpserver import Context

from .client import HMCPClient
from .descriptors import BusType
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


def _bytes(value: str) -> bytes:
  try:
    return bytes.fromhex(value)
  except ValueError as e:
    raise ValueError("hex data must contain valid hexadecimal bytes") from e


def _bus_type(value: str) -> BusType:
  try:
    return BusType[value.strip().upper()]
  except KeyError as e:
    raise ValueError("bus_type must be one of: i2c, spi, uart, can") from e


@mcp.tool()
async def hmcp_ping(ctx: Context[GatewayState]) -> dict:
  """Check whether the connected HMCP device is responding."""
  return {"ok": await _client(ctx).ping()}


@mcp.tool()
async def hmcp_get_device(ctx: Context[GatewayState]) -> dict:
  """Return HMCP device identity and readable protocol capabilities."""
  dev = await _client(ctx).get_device()
  data = asdict(dev)
  data["capabilities"] = dev.capabilities
  return data


@mcp.tool()
async def hmcp_get_capabilities(ctx: Context[GatewayState]) -> dict:
  """Return raw and readable HMCP capabilities exposed by the connected device."""
  client = _client(ctx)
  if client.device is None:
    await client.get_device()
  dev = client.device
  return {
    "bitmap": dev.caps if dev else 0,
    "hex": f"0x{dev.caps:08X}" if dev else "0x00000000",
    "features": dev.capabilities if dev else []
  }


@mcp.tool()
async def hmcp_get_descriptor(ctx: Context[GatewayState]) -> dict:
  """Return the board descriptor summary including pin and bus counts."""
  desc = await _client(ctx).get_descriptor()
  return asdict(desc)


@mcp.tool()
async def hmcp_get_pin_info(pin: int, ctx: Context[GatewayState]) -> dict:
  """Return physical capabilities and channel mappings for one board pin."""
  info = await _client(ctx).get_pin_info(pin)
  data = asdict(info)
  data["capabilities"] = info.capabilities
  return data


@mcp.tool()
async def hmcp_list_pins(ctx: Context[GatewayState]) -> list[dict]:
  """Return descriptor information for every board pin."""
  result = []
  for info in await _client(ctx).list_pins():
    data = asdict(info)
    data["capabilities"] = info.capabilities
    result.append(data)
  return result


@mcp.tool()
async def hmcp_get_bus_info(bus_type: str, index: int, ctx: Context[GatewayState]) -> dict:
  """Return bus speed and pin routing for an I2C, SPI, UART, or CAN instance."""
  info = await _client(ctx).get_bus_info(_bus_type(bus_type), index)
  data = asdict(info)
  data["type_name"] = info.type_name
  return data


@mcp.tool()
async def gpio_config(pin: int, mode: int, pull: int, ctx: Context[GatewayState]) -> dict:
  """Configure one GPIO pin. mode and pull use HMCP numeric enums."""
  await _client(ctx).gpio_config(pin, mode, pull)
  return {"ok": True, "pin": pin, "mode": mode, "pull": pull}


@mcp.tool()
async def gpio_write(pin: int, value: bool, ctx: Context[GatewayState]) -> dict:
  """Set one GPIO output low or high."""
  await _client(ctx).gpio_write(pin, value)
  return {"ok": True, "pin": pin, "value": value}


@mcp.tool()
async def gpio_read(pin: int, ctx: Context[GatewayState]) -> dict:
  """Read one GPIO pin."""
  value = await _client(ctx).gpio_read(pin)
  return {"pin": pin, "value": value}


@mcp.tool()
async def i2c_init(bus: int, speed_hz: int, ctx: Context[GatewayState]) -> dict:
  """Initialize an I2C bus at the requested clock speed."""
  await _client(ctx).i2c_init(bus, speed_hz)
  return {"ok": True, "bus": bus, "speed_hz": speed_hz}


@mcp.tool()
async def i2c_write(bus: int, address: int, data_hex: str, ctx: Context[GatewayState]) -> dict:
  """Write hexadecimal bytes to an I2C address."""
  data = _bytes(data_hex)
  await _client(ctx).i2c_write(bus, address, data)
  return {"ok": True, "bus": bus, "address": address, "written": len(data)}


@mcp.tool()
async def i2c_read(bus: int, address: int, length: int, ctx: Context[GatewayState]) -> dict:
  """Read bytes from an I2C address."""
  data = await _client(ctx).i2c_read(bus, address, length)
  return {"bus": bus, "address": address, "data_hex": data.hex().upper(), "length": len(data)}


@mcp.tool()
async def i2c_write_read(bus: int, address: int, write_hex: str, read_length: int, ctx: Context[GatewayState]) -> dict:
  """Perform a combined I2C write then repeated-start read transaction."""
  data = await _client(ctx).i2c_write_read(bus, address, _bytes(write_hex), read_length)
  return {"bus": bus, "address": address, "data_hex": data.hex().upper(), "length": len(data)}


@mcp.tool()
async def spi_init(bus: int, speed_hz: int, mode: int, bit_order: int, ctx: Context[GatewayState]) -> dict:
  """Initialize an SPI bus. mode is 0..3 and bit_order is an HMCP numeric enum."""
  await _client(ctx).spi_init(bus, speed_hz, mode, bit_order)
  return {"ok": True, "bus": bus, "speed_hz": speed_hz, "mode": mode, "bit_order": bit_order}


@mcp.tool()
async def spi_transfer(bus: int, data_hex: str, ctx: Context[GatewayState]) -> dict:
  """Perform a full duplex SPI transfer."""
  data = await _client(ctx).spi_transfer(bus, _bytes(data_hex))
  return {"bus": bus, "data_hex": data.hex().upper(), "length": len(data)}


@mcp.tool()
async def uart_init(bus: int, baud: int, data_bits: int, stop_bits: int, parity: int, ctx: Context[GatewayState]) -> dict:
  """Initialize a UART instance with HMCP serial settings."""
  await _client(ctx).uart_init(bus, baud, data_bits, stop_bits, parity)
  return {"ok": True, "bus": bus, "baud": baud}


@mcp.tool()
async def uart_write(bus: int, data_hex: str, ctx: Context[GatewayState]) -> dict:
  """Write raw hexadecimal bytes to a UART instance."""
  data = _bytes(data_hex)
  await _client(ctx).uart_write(bus, data)
  return {"ok": True, "bus": bus, "written": len(data)}


@mcp.tool()
async def uart_read(bus: int, length: int, ctx: Context[GatewayState]) -> dict:
  """Read up to the requested number of bytes from a UART instance."""
  data = await _client(ctx).uart_read(bus, length)
  return {"bus": bus, "data_hex": data.hex().upper(), "length": len(data)}


@mcp.tool()
async def hmcp_raw_call(cmd: int, payload_hex: str, ctx: Context[GatewayState]) -> dict:
  """Send one raw HMCP command for protocol development and device-specific extensions."""
  if cmd < 0 or cmd > 0xFFFF:
    raise ValueError("cmd must be in range 0..65535")
  body = await _client(ctx).raw(cmd, _bytes(payload_hex))
  return {"cmd": cmd, "payload_hex": body.hex().upper(), "length": len(body)}
