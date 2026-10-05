from __future__ import annotations

from typing import Any

from .base import GatewayDevice

_REGISTRY: dict[str, type[GatewayDevice]] = {}


def register(cls: type[GatewayDevice]) -> type[GatewayDevice]:
  key = cls.metadata.key
  if key in _REGISTRY:
    raise ValueError(f"duplicate gateway device key: {key}")
  _REGISTRY[key] = cls
  return cls


def get(key: str) -> type[GatewayDevice]:
  try:
    return _REGISTRY[key]
  except KeyError as e:
    raise KeyError(f"unknown gateway device: {key}") from e


def classes() -> tuple[type[GatewayDevice], ...]:
  return tuple(_REGISTRY[key] for key in sorted(_REGISTRY))


def create(key: str, client, **config: Any):
  return get(key)(client, **config)


def list_devices() -> list[dict[str, Any]]:
  rows = []
  for key in sorted(_REGISTRY):
    meta = _REGISTRY[key].metadata
    rows.append({
      "key": meta.key,
      "name": meta.name,
      "category": meta.category,
      "interfaces": list(meta.interfaces),
      "description": meta.description,
      "default_address": meta.default_address,
      "candidate_addresses": list(meta.candidate_addresses),
    })
  return rows
