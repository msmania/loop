"""Background task that snapshots the leaderboard every 100 engine ticks."""

from __future__ import annotations

import asyncio
from collections import Counter

import structlog
from sqlalchemy import delete, select
from sqlalchemy.ext.asyncio import AsyncSession

from config import settings
from db.postgres import async_session_factory
from db.redis import get_redis
from models.entity import Entity
from models.lineage import LeaderboardSnapshot
from models.user import User

log = structlog.get_logger(__name__)

_SNAPSHOT_EVERY_TICKS = 100
_KEEP_PER_USER = 10


class LeaderboardUpdater:
    def __init__(self, poll_interval: float = 5.0) -> None:
        self._task: asyncio.Task | None = None
        self._stop = asyncio.Event()
        self._poll_interval = poll_interval
        self._last_bucket = -1

    async def start(self) -> None:
        self._stop.clear()
        self._task = asyncio.create_task(self._loop(), name="leaderboard-updater")
        log.info("leaderboard_updater_started")

    async def stop(self) -> None:
        self._stop.set()
        if self._task is not None:
            self._task.cancel()
            await asyncio.gather(self._task, return_exceptions=True)
            self._task = None
        log.info("leaderboard_updater_stopped")

    async def _loop(self) -> None:
        while not self._stop.is_set():
            try:
                await self._maybe_update()
            except asyncio.CancelledError:
                break
            except Exception:
                log.warning("leaderboard_update_error", exc_info=True)
            try:
                await asyncio.wait_for(
                    self._stop.wait(), timeout=self._poll_interval
                )
            except asyncio.TimeoutError:
                pass

    async def _maybe_update(self) -> None:
        redis = get_redis()
        raw = await redis.get(settings.current_tick_key)
        if raw is None:
            return
        try:
            tick = int(raw)
        except (TypeError, ValueError):
            return

        bucket = tick // _SNAPSHOT_EVERY_TICKS
        if bucket <= self._last_bucket:
            return
        self._last_bucket = bucket

        async with async_session_factory() as db:
            await self._snapshot(db, tick)
            await db.commit()
        log.info("leaderboard_snapshot_written", tick=tick)

    async def _snapshot(self, db: AsyncSession, tick: int) -> None:
        # Owners that currently have at least one living entity.
        owners_result = await db.execute(
            select(Entity.owner_id)
            .where(Entity.alive.is_(True), Entity.owner_id.is_not(None))
            .distinct()
        )
        owner_ids = [row[0] for row in owners_result.all()]

        for owner_id in owner_ids:
            user = await db.get(User, owner_id)
            if user is None:
                continue

            rows_result = await db.execute(
                select(Entity).where(Entity.owner_id == owner_id)
            )
            entities = list(rows_result.scalars().all())
            if not entities:
                continue

            total_descendants = sum(1 for e in entities if e.generation > 0)
            longest_lived = max(
                ((e.death_tick if e.death_tick is not None else tick) - e.born_tick)
                for e in entities
            )
            generations_deep = max(e.generation for e in entities)

            diet_counter: Counter[str] = Counter()
            for e in entities:
                if not e.alive:
                    continue
                diet = (e.traits_snapshot or {}).get("diet")
                if isinstance(diet, str) and diet:
                    diet_counter[diet] += 1
            dominant_diet = (
                diet_counter.most_common(1)[0][0] if diet_counter else None
            )

            db.add(
                LeaderboardSnapshot(
                    snapshot_tick=tick,
                    owner_id=owner_id,
                    username=user.username,
                    total_descendants=total_descendants,
                    longest_lived_ticks=max(longest_lived, 0),
                    generations_deep=generations_deep,
                    dominant_diet=dominant_diet,
                )
            )
            await db.flush()
            await self._prune(db, owner_id)

    async def _prune(self, db: AsyncSession, owner_id) -> None:
        """Keep only the newest ``_KEEP_PER_USER`` snapshots per user."""
        stale = (
            select(LeaderboardSnapshot.id)
            .where(LeaderboardSnapshot.owner_id == owner_id)
            .order_by(
                LeaderboardSnapshot.snapshot_tick.desc(),
                LeaderboardSnapshot.snapshot_at.desc(),
            )
            .offset(_KEEP_PER_USER)
        )
        await db.execute(
            delete(LeaderboardSnapshot).where(LeaderboardSnapshot.id.in_(stale))
        )


updater = LeaderboardUpdater()
