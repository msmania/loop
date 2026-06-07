"""WebSocket endpoint and the broadcast ConnectionManager.

Clients connect to ``/ws?token=<access_jwt>``. The server sends a ``hello`` plus
the latest snapshot keyframe, then streams ``snapshot``/``stats``/``events``.
Clients may send ``set_viewport`` (server filters snapshots to that rectangle),
``follow``/``unfollow`` (always include an entity), and ``ping``.
See schemas/ws.py for the full contract.
"""

from __future__ import annotations

import asyncio
import json

import structlog
from fastapi import APIRouter, WebSocket, WebSocketDisconnect

from config import settings
from db.redis import get_redis
from services.auth_service import decode_token

log = structlog.get_logger(__name__)
router = APIRouter()


class Client:
    """Per-connection state."""

    __slots__ = ("ws", "user_id", "is_admin", "viewport", "followed")

    def __init__(self, ws: WebSocket, user_id: str | None, is_admin: bool) -> None:
        self.ws = ws
        self.user_id = user_id
        self.is_admin = is_admin
        self.viewport: tuple[float, float, float, float] | None = None
        self.followed: str | None = None

    def wants(self, snap: dict) -> bool:
        """Whether an entity snap falls inside this client's viewport/follow set."""
        if self.followed is not None and snap.get("id") == self.followed:
            return True
        if self.viewport is None:
            return True
        x, y = snap.get("x", 0.0), snap.get("y", 0.0)
        minx, miny, maxx, maxy = self.viewport
        return minx <= x <= maxx and miny <= y <= maxy


class ConnectionManager:
    """Tracks active WebSocket clients and fans out messages to all of them."""

    def __init__(self) -> None:
        self._clients: dict[WebSocket, Client] = {}
        self._lock = asyncio.Lock()

    async def connect(self, ws: WebSocket, user_id: str | None, is_admin: bool) -> Client:
        await ws.accept()
        client = Client(ws, user_id, is_admin)
        async with self._lock:
            self._clients[ws] = client
        return client

    async def disconnect(self, ws: WebSocket) -> None:
        async with self._lock:
            self._clients.pop(ws, None)

    @property
    def count(self) -> int:
        return len(self._clients)

    async def _snapshot_clients(self) -> list[Client]:
        async with self._lock:
            return list(self._clients.values())

    async def broadcast(self, message: dict) -> None:
        """Send a message verbatim to every client concurrently."""
        clients = await self._snapshot_clients()
        if not clients:
            return
        results = await asyncio.gather(*(self._send(c, message) for c in clients))
        await self._reap(results)

    async def broadcast_snapshot(self, snapshot: dict) -> None:
        """Fan out a position frame, filtered per-client to its viewport.

        Full keyframes are filtered by viewport; delta frames keep their
        ``removed`` list intact (clients must drop those regardless of viewport).
        """
        clients = await self._snapshot_clients()
        if not clients:
            return
        entities = snapshot.get("entities", [])
        removed = snapshot.get("removed")

        async def _send_filtered(c: Client) -> WebSocket | None:
            if c.viewport is None and c.followed is None:
                msg = snapshot
            else:
                visible = [e for e in entities if c.wants(e)]
                msg = {**snapshot, "entities": visible}
                if removed is not None:
                    msg["removed"] = removed
            return await self._send(c, msg)

        results = await asyncio.gather(*(_send_filtered(c) for c in clients))
        await self._reap(results)

    async def _send(self, client: Client, message: dict) -> WebSocket | None:
        try:
            await client.ws.send_json(message)
            return None
        except Exception:
            return client.ws  # mark for removal

    async def _reap(self, results) -> None:
        dead = [ws for ws in results if ws is not None]
        if dead:
            async with self._lock:
                for ws in dead:
                    self._clients.pop(ws, None)


# Single shared instance used by the WS route and the engine bridge.
manager = ConnectionManager()


async def _send_initial_state(ws: WebSocket, running: bool, tick_rate: float, tick: int) -> None:
    """On connect, send the latest snapshot keyframe from the engine cache."""
    try:
        redis = get_redis()
        cached = await redis.get(settings.snapshot_latest_key)
        if cached:
            await ws.send_json(json.loads(cached))
    except Exception:
        log.warning("ws_initial_snapshot_failed", exc_info=True)


async def _world_status() -> tuple[bool, float, int]:
    """Read running/tick_rate/tick from the engine status cache (best effort)."""
    try:
        redis = get_redis()
        raw = await redis.get(settings.status_state_key)
        if raw:
            s = json.loads(raw)
            return bool(s.get("running", False)), float(s.get("tick_rate", 0.0)), int(s.get("tick", 0))
    except Exception:
        pass
    return False, 0.0, 0


@router.websocket("/ws")
async def websocket_endpoint(ws: WebSocket) -> None:
    user_id: str | None = None
    is_admin = False
    token = ws.query_params.get("token")
    if token:
        try:
            payload = decode_token(token)
            if payload.get("type") == "access":
                user_id = payload.get("sub")
                is_admin = bool(payload.get("adm", False))
        except Exception:
            user_id = None

    # Auth is required unless explicitly disabled (tests/local).
    if settings.is_production and user_id is None:
        await ws.close(code=4401)
        return

    client = await manager.connect(ws, user_id, is_admin)
    try:
        running, tick_rate, tick = await _world_status()
        await ws.send_json(
            {
                "type": "hello",
                "world": settings.world_id,
                "tick": tick,
                "tick_rate": tick_rate,
                "running": running,
                "user_id": user_id,
                "is_admin": is_admin,
            }
        )
        await _send_initial_state(ws, running, tick_rate, tick)

        while True:
            msg = await ws.receive_json()
            await _handle_client_message(ws, client, msg)
    except WebSocketDisconnect:
        pass
    except Exception:
        log.warning("ws_loop_error", exc_info=True)
    finally:
        await manager.disconnect(ws)


async def _handle_client_message(ws: WebSocket, client: Client, msg: dict) -> None:
    mtype = msg.get("type")
    if mtype == "set_viewport":
        try:
            client.viewport = (
                float(msg["min_x"]),
                float(msg["min_y"]),
                float(msg["max_x"]),
                float(msg["max_y"]),
            )
            await ws.send_json({"type": "ack", "viewport": list(client.viewport)})
        except (KeyError, TypeError, ValueError):
            await ws.send_json({"type": "error", "code": "bad_viewport", "message": "invalid viewport"})
    elif mtype == "follow":
        client.followed = msg.get("entity_id")
        await ws.send_json({"type": "ack", "following": client.followed})
    elif mtype == "unfollow":
        client.followed = None
        await ws.send_json({"type": "ack", "following": None})
    elif mtype == "ping":
        await ws.send_json({"type": "pong"})
    else:
        await ws.send_json({"type": "error", "code": "unknown", "message": "unknown message type"})
