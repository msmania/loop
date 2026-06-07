"""Redis pub/sub bridge between the FastAPI app and the Go simulation engine.

It subscribes to the world telemetry channels and fans them out to WebSocket
clients while projecting durable state into the databases:

* ``snapshot`` -> broadcast position frames to WS (engine caches snapshot:latest)
* ``stats``    -> persist to Mongo (time series) + broadcast
* ``events``   -> project births/deaths into Postgres lineage + broadcast

Births/deaths are projected from explicit per-entity events that carry parent
UUIDs, so there is no same-tick ordering ambiguity. Subscriptions auto-reconnect
with exponential backoff (capped at 30s). World commands are sent via
``services.world_service`` (not here).
"""

from __future__ import annotations

import asyncio
import json
import uuid
from datetime import datetime, timezone

import structlog

from config import settings
from db.mongo import tick_stats, world_events
from db.postgres import async_session_factory
from db.redis import get_redis
from models.entity import Entity
from routes.ws import manager
from services import lineage_service

log = structlog.get_logger(__name__)

_MAX_BACKOFF = 30.0

# Interaction event kinds worth sampling into Mongo for replay (births/deaths are
# already projected into Postgres; combat/mate/predation are high-volume).
_SAMPLED_EVENT_KINDS = {"combat", "mate", "predation", "infect", "env"}


def _parse_uuid(value) -> uuid.UUID | None:
    if not value:
        return None
    try:
        return uuid.UUID(str(value))
    except (ValueError, TypeError):
        return None


def _now() -> datetime:
    return datetime.now(timezone.utc)


class EngineBridge:
    def __init__(self) -> None:
        self._tasks: list[asyncio.Task] = []
        self._stop = asyncio.Event()

    async def start(self) -> None:
        self._stop.clear()
        self._tasks = [
            asyncio.create_task(
                self._subscribe_loop(settings.snapshot_channel, self._handle_snapshot),
                name="engine-snapshot",
            ),
            asyncio.create_task(
                self._subscribe_loop(settings.stats_channel, self._handle_stats),
                name="engine-stats",
            ),
            asyncio.create_task(
                self._subscribe_loop(settings.events_channel, self._handle_events),
                name="engine-events",
            ),
        ]
        log.info("engine_bridge_started")

    async def stop(self) -> None:
        self._stop.set()
        for t in self._tasks:
            t.cancel()
        await asyncio.gather(*self._tasks, return_exceptions=True)
        self._tasks = []
        log.info("engine_bridge_stopped")

    async def _subscribe_loop(self, channel: str, handler) -> None:
        backoff = 1.0
        while not self._stop.is_set():
            pubsub = None
            try:
                redis = get_redis()
                pubsub = redis.pubsub()
                await pubsub.subscribe(channel)
                backoff = 1.0
                log.info("engine_bridge_subscribed", channel=channel)

                async for message in pubsub.listen():
                    if self._stop.is_set():
                        break
                    if message.get("type") != "message":
                        continue
                    try:
                        payload = json.loads(message.get("data"))
                    except (TypeError, ValueError):
                        log.warning("engine_bridge_bad_json", channel=channel)
                        continue
                    try:
                        await handler(payload)
                    except Exception:
                        log.warning(
                            "engine_bridge_handler_error", channel=channel, exc_info=True
                        )
            except asyncio.CancelledError:
                break
            except Exception:
                log.warning(
                    "engine_bridge_connection_error",
                    channel=channel,
                    backoff=backoff,
                    exc_info=True,
                )
                await asyncio.sleep(backoff)
                backoff = min(backoff * 2, _MAX_BACKOFF)
            finally:
                if pubsub is not None:
                    try:
                        await pubsub.unsubscribe(channel)
                        await pubsub.aclose()
                    except Exception:
                        pass

    # ---- snapshot ---- #
    async def _handle_snapshot(self, payload: dict) -> None:
        # The engine keeps snapshot:latest current; we just fan out for rendering.
        await manager.broadcast_snapshot(payload)

    # ---- stats ---- #
    async def _handle_stats(self, payload: dict) -> None:
        doc = dict(payload)
        doc["ts"] = _now()
        try:
            await tick_stats().insert_one(doc)
        except Exception:
            log.warning("stats_mongo_write_failed", exc_info=True)
        await manager.broadcast(payload)

    # ---- events ---- #
    async def _handle_events(self, payload: dict) -> None:
        events = payload.get("events", []) or []
        tick = payload.get("tick")

        births = [e for e in events if e.get("k") == "birth"]
        deaths = [e for e in events if e.get("k") == "death"]
        if births or deaths:
            async with async_session_factory() as db:
                try:
                    for birth in births:
                        await self._apply_birth(db, birth, tick)
                    for death in deaths:
                        await self._apply_death(db, death, tick)
                    await db.commit()
                except Exception:
                    await db.rollback()
                    log.warning("event_projection_failed", tick=tick, exc_info=True)

        # Sample non-lineage events to Mongo for replay (best effort).
        sampled = [e for e in events if e.get("k") in _SAMPLED_EVENT_KINDS]
        if sampled:
            try:
                await world_events().insert_one(
                    {"tick": tick, "events": sampled, "ts": _now()}
                )
            except Exception:
                log.warning("world_events_mongo_write_failed", exc_info=True)

        # Fan out the whole frame for visualization.
        await manager.broadcast(payload)

    async def _apply_birth(self, db, birth: dict, tick) -> None:
        entity_id = _parse_uuid(birth.get("id"))
        if entity_id is None:
            return
        parent_a = _parse_uuid(birth.get("parentA"))
        parent_b = _parse_uuid(birth.get("parentB"))
        owner_id = _parse_uuid(birth.get("owner"))

        # Validate parent rows exist (engine UUIDs for wild ancestors may not).
        valid_a = parent_a if parent_a and await db.get(Entity, parent_a) else None
        valid_b = parent_b if parent_b and await db.get(Entity, parent_b) else None

        diet = birth.get("diet")
        traits = {"diet": diet} if isinstance(diet, str) and diet else {}

        entity = await db.get(Entity, entity_id)
        if entity is None:
            entity = Entity(id=entity_id)
            db.add(entity)
        entity.parent_a_id = valid_a
        entity.parent_b_id = valid_b
        entity.owner_id = owner_id
        entity.born_tick = int(tick) if tick is not None else 0
        entity.alive = True
        entity.generation = int(birth.get("gen", 0) or 0)
        if traits:
            entity.traits_snapshot = traits

        await db.flush()
        await lineage_service.insert_edges(db, entity_id, valid_a, valid_b)

    async def _apply_death(self, db, death: dict, tick) -> None:
        entity_id = _parse_uuid(death.get("id"))
        if entity_id is None:
            return
        entity = await db.get(Entity, entity_id)
        if entity is None:
            return
        entity.alive = False
        entity.death_tick = int(tick) if tick is not None else None
        entity.cause_of_death = (death.get("cause") or "")[:64] or None


bridge = EngineBridge()
