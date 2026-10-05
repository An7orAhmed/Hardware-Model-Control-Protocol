from __future__ import annotations

import json

from mcp.server.mcpserver import Context

from .catalog.manager import DeviceManager


def register_catalog_tools(mcp, get_client):
  managers = {}

  def manager(ctx: Context):
    client = get_client(ctx)
    key = id(client)
    if key not in managers:
      managers[key] = DeviceManager(client)
    return managers[key]

  @mcp.tool()
  async def gateway_catalog_list(ctx: Context) -> list[dict]:
    """List gateway-side predefined sensors, displays, chips, expanders and their supported high-level operations."""
    return manager(ctx).catalog()

  @mcp.tool()
  async def gateway_device_call(device: str, operation: str, config_json: str, args_json: str, ctx: Context) -> dict:
    """Run a predefined gateway device sequence. config_json selects bus/address/options; args_json supplies operation arguments. Hex byte arguments use a *_hex field name."""
    try:
      config = json.loads(config_json) if config_json.strip() else {}
      args = json.loads(args_json) if args_json.strip() else {}
    except json.JSONDecodeError as e:
      raise ValueError("config_json and args_json must contain JSON objects") from e
    if not isinstance(config, dict) or not isinstance(args, dict):
      raise ValueError("config_json and args_json must decode to JSON objects")
    result = await manager(ctx).call(device, operation, config, args)
    return {"device": device, "operation": operation, "result": result}

  @mcp.tool()
  async def gateway_i2c_scan(bus: int, speed_hz: int, start_address: int, end_address: int, ctx: Context) -> dict:
    """Safely scan an I2C bus and rank catalog matches. The scan performs address ACK probes plus non-destructive read-only identity checks when a driver provides one."""
    return await manager(ctx).i2c_scan(bus, speed_hz, start_address, end_address)

  @mcp.tool()
  async def gateway_i2c_identify(address: int, bus: int, speed_hz: int, ctx: Context) -> dict:
    """Run safe catalog identification probes for one known responding I2C address."""
    return await manager(ctx).i2c_identify(address, bus, speed_hz)
