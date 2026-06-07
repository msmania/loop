"""Leaderboard routes (public): reads the latest snapshot batch."""

from __future__ import annotations

from fastapi import APIRouter, Depends
from sqlalchemy import func, select
from sqlalchemy.ext.asyncio import AsyncSession

from db.postgres import get_session
from models.lineage import LeaderboardSnapshot
from schemas.lineage import LeaderboardEntry

router = APIRouter(prefix="/leaderboard", tags=["leaderboard"])

_TOP_N = 20


async def _latest_tick(db: AsyncSession) -> int | None:
    result = await db.execute(select(func.max(LeaderboardSnapshot.snapshot_tick)))
    return result.scalar_one_or_none()


def _to_entry(row: LeaderboardSnapshot) -> LeaderboardEntry:
    return LeaderboardEntry(
        owner_id=str(row.owner_id),
        username=row.username,
        total_descendants=row.total_descendants,
        longest_lived_ticks=row.longest_lived_ticks,
        generations_deep=row.generations_deep,
        dominant_diet=row.dominant_diet,
        snapshot_tick=row.snapshot_tick,
    )


async def _top_by(db: AsyncSession, order_column) -> list[LeaderboardEntry]:
    latest = await _latest_tick(db)
    if latest is None:
        return []
    result = await db.execute(
        select(LeaderboardSnapshot)
        .where(LeaderboardSnapshot.snapshot_tick == latest)
        .order_by(order_column.desc())
        .limit(_TOP_N)
    )
    return [_to_entry(r) for r in result.scalars().all()]


@router.get("", response_model=list[LeaderboardEntry])
async def leaderboard(db: AsyncSession = Depends(get_session)) -> list[LeaderboardEntry]:
    return await _top_by(db, LeaderboardSnapshot.total_descendants)


@router.get("/longest", response_model=list[LeaderboardEntry])
async def leaderboard_longest(
    db: AsyncSession = Depends(get_session),
) -> list[LeaderboardEntry]:
    return await _top_by(db, LeaderboardSnapshot.longest_lived_ticks)


@router.get("/generations", response_model=list[LeaderboardEntry])
async def leaderboard_generations(
    db: AsyncSession = Depends(get_session),
) -> list[LeaderboardEntry]:
    return await _top_by(db, LeaderboardSnapshot.generations_deep)
