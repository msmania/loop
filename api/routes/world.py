"""World-control routes for the single shared simulation.

Play/pause/speed/reset are admin-gated; status and stats reads are open to any
authenticated user. Control verbs are relayed to the engine over Redis.
"""

from __future__ import annotations

from fastapi import APIRouter, Depends, Query, status
from sqlalchemy import update
from sqlalchemy.ext.asyncio import AsyncSession

from config import settings
from db.mongo import tick_stats
from db.postgres import get_session
from middleware.auth import get_current_user, require_admin
from middleware.rate_limit import rate_limiter
from models.entity import Entity
from models.user import User
from schemas.world import CommandResult, SpeedRequest, WorldStatus
from services import world_service

router = APIRouter(prefix="/world", tags=["world"])

_admin_limited = [Depends(require_admin), rate_limiter(settings.rate_limit_command)]


@router.get("/status", response_model=WorldStatus)
async def world_status(_: User = Depends(get_current_user)) -> WorldStatus:
    return await world_service.get_status()


@router.post("/play", response_model=CommandResult, dependencies=_admin_limited)
async def play() -> CommandResult:
    return await world_service.send_command({"cmd": "play"})


@router.post("/pause", response_model=CommandResult, dependencies=_admin_limited)
async def pause() -> CommandResult:
    return await world_service.send_command({"cmd": "pause"})


@router.post("/speed", response_model=CommandResult, dependencies=_admin_limited)
async def set_speed(body: SpeedRequest) -> CommandResult:
    return await world_service.send_command({"cmd": "set_speed", "tick_rate": body.tick_rate})


@router.post("/reset", response_model=CommandResult, dependencies=_admin_limited)
async def reset(db: AsyncSession = Depends(get_session)) -> CommandResult:
    """Clear the live world. Historical lineage/leaderboard rows are preserved;
    currently-living entities are marked dead so the projection matches the now
    empty engine population."""
    result = await world_service.send_command({"cmd": "reset"})
    tick = result.status.tick if result.status else 0
    await db.execute(
        update(Entity)
        .where(Entity.alive.is_(True))
        .values(alive=False, death_tick=tick, cause_of_death="reset")
    )
    await db.commit()
    return result


@router.get("/stats")
async def latest_stats(_: User = Depends(get_current_user)) -> dict:
    doc = await tick_stats().find_one(sort=[("tick", -1)])
    if doc is None:
        return {}
    doc.pop("_id", None)
    doc.pop("ts", None)
    return doc


@router.get("/stats/history")
async def stats_history(
    limit: int = Query(default=200, ge=1, le=2000),
    _: User = Depends(get_current_user),
) -> list[dict]:
    cursor = tick_stats().find().sort("tick", -1).limit(limit)
    docs = await cursor.to_list(length=limit)
    for d in docs:
        d.pop("_id", None)
        d.pop("ts", None)
    return list(reversed(docs))
