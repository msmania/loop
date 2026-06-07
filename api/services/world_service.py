"""World-control service: send commands to the engine and read world status.

Commands are published on the engine's command channel; the engine acknowledges
on the status channel with a matching correlation id. This module also exposes
the latest status (for ``/world/status`` and ``/health``) by reading the
engine's status:state key — its presence (TTL-backed heartbeat) means the engine
is connected.
"""

from __future__ import annotations

import asyncio
import json
import uuid

import structlog

from config import settings
from db.redis import get_redis
from schemas.world import CommandResult, WorldStatus

log = structlog.get_logger(__name__)

_ACK_TIMEOUT = 2.0


def _status_from_payload(payload: dict) -> WorldStatus:
    return WorldStatus(
        world=payload.get("world", settings.world_id),
        running=bool(payload.get("running", False)),
        tick_rate=float(payload.get("tick_rate", 0.0)),
        tick=int(payload.get("tick", 0)),
        entity_count=int(payload.get("entity_count", 0)),
        engine_connected=True,
    )


async def get_status() -> WorldStatus:
    """Return the latest world status; engine_connected reflects key presence."""
    redis = get_redis()
    raw = await redis.get(settings.status_state_key)
    if not raw:
        return WorldStatus(world=settings.world_id, engine_connected=False)
    try:
        return _status_from_payload(json.loads(raw))
    except (TypeError, ValueError):
        return WorldStatus(world=settings.world_id, engine_connected=False)


async def publish_command(command: dict) -> None:
    """Fire-and-forget a command to the engine (no ack wait)."""
    redis = get_redis()
    command.setdefault("type", "command")
    await redis.publish(settings.commands_channel, json.dumps(command))


async def send_command(command: dict, *, await_ack: bool = True) -> CommandResult:
    """Publish a command and optionally wait for the engine's status ack.

    A correlation id is attached so the matching ack can be identified. On
    timeout the command was still sent; we fall back to the cached status.
    """
    command = dict(command)
    command["type"] = "command"
    cmd_id = str(uuid.uuid4())
    command["id"] = cmd_id

    if not await_ack:
        await publish_command(command)
        return CommandResult(ok=True, acknowledged=False, status=await get_status())

    redis = get_redis()
    pubsub = redis.pubsub()
    await pubsub.subscribe(settings.status_channel)
    try:
        await redis.publish(settings.commands_channel, json.dumps(command))
        result = await _await_ack(pubsub, cmd_id)
        if result is not None:
            return result
    except Exception:
        log.warning("world_command_failed", cmd=command.get("cmd"), exc_info=True)
    finally:
        try:
            await pubsub.unsubscribe(settings.status_channel)
            await pubsub.aclose()
        except Exception:
            pass

    # No ack in time: report the command as sent but unacknowledged.
    return CommandResult(ok=True, acknowledged=False, status=await get_status())


async def _await_ack(pubsub, cmd_id: str) -> CommandResult | None:
    async def _listen() -> CommandResult | None:
        async for message in pubsub.listen():
            if message.get("type") != "message":
                continue
            try:
                payload = json.loads(message.get("data"))
            except (TypeError, ValueError):
                continue
            if payload.get("ack") != cmd_id:
                continue
            return CommandResult(
                ok=bool(payload.get("ok", False)),
                acknowledged=True,
                status=_status_from_payload(payload),
                error=payload.get("error") or None,
            )
        return None

    try:
        return await asyncio.wait_for(_listen(), timeout=_ACK_TIMEOUT)
    except asyncio.TimeoutError:
        return None
