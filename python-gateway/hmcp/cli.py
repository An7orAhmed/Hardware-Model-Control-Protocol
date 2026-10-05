from __future__ import annotations

import argparse

from . import server


def build_parser() -> argparse.ArgumentParser:
  p = argparse.ArgumentParser(prog="hmcp-gateway")
  p.add_argument("--transport", choices=["stdio", "http"], default="stdio")
  p.add_argument("--port", required=True, help="MCU serial port such as /dev/ttyACM0 or COM4")
  p.add_argument("--baud", type=int, default=115200)
  p.add_argument("--timeout", type=float, default=2.0)
  p.add_argument("--host", default="127.0.0.1", help="MCP HTTP bind host")
  p.add_argument("--http-port", type=int, default=8000, help="MCP HTTP listen port")
  p.add_argument("--path", default="/mcp", help="MCP Streamable HTTP path")
  return p


def main() -> None:
  args = build_parser().parse_args()
  server.config = server.GatewayConfig(args.port, args.baud, args.timeout)

  if args.transport == "stdio":
    server.mcp.run()
    return

  server.mcp.run(
    transport="streamable-http",
    host=args.host,
    port=args.http_port,
    streamable_http_path=args.path
  )


if __name__ == "__main__":
  main()
