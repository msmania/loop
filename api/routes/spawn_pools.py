"""Spawn-pool routes: owner-scoped CRUD over the shared world's spawn zones.

Creating/updating a pool persists it and replays it to the engine as a command.
Pools carry a genome template (the owner's saved genome); the engine seeds
homozygous founders from it into the pool's zone over time.
"""

from __future__ import annotations

import base64
import uuid

from fastapi import APIRouter, Depends, HTTPException, Query, status
from sqlalchemy import func, select
from sqlalchemy.ext.asyncio import AsyncSession

from config import settings
from db.postgres import get_session
from middleware.auth import get_current_user
from middleware.rate_limit import rate_limiter
from models.genome import Genome
from models.spawn_pool import SpawnPool
from models.user import User
from schemas.spawn_pool import SpawnPoolCreate, SpawnPoolOut, SpawnPoolUpdate, ZoneSchema
from services import genome_service, world_service

router = APIRouter(prefix="/spawn-pools", tags=["spawn-pools"])


def _validate_zone(zone: ZoneSchema) -> None:
    if not (0 <= zone.min_x <= settings.world_width and 0 <= zone.max_x <= settings.world_width):
        raise HTTPException(status.HTTP_422_UNPROCESSABLE_ENTITY, "zone x outside world bounds")
    if not (0 <= zone.min_y <= settings.world_height and 0 <= zone.max_y <= settings.world_height):
        raise HTTPException(status.HTTP_422_UNPROCESSABLE_ENTITY, "zone y outside world bounds")


def _enforce_limits(rate_per_tick: float, cap: int) -> None:
    if rate_per_tick > settings.max_pool_rate_per_tick:
        raise HTTPException(
            status.HTTP_422_UNPROCESSABLE_ENTITY,
            f"rate_per_tick exceeds limit {settings.max_pool_rate_per_tick}",
        )
    if cap > settings.max_pool_cap:
        raise HTTPException(
            status.HTTP_422_UNPROCESSABLE_ENTITY, f"cap exceeds limit {settings.max_pool_cap}"
        )


async def _pool_command(db: AsyncSession, pool: SpawnPool, cmd: str) -> dict:
    """Build an add/update_spawn_pool engine command from a pool row."""
    genome = await db.get(Genome, pool.genome_id)
    genome_b64 = base64.b64encode(genome.raw_bytes).decode("ascii") if genome else ""
    return {
        "cmd": cmd,
        "pool": {
            "id": str(pool.id),
            "owner_id": str(pool.owner_id),
            "zone": {
                "min_x": pool.zone_min_x,
                "min_y": pool.zone_min_y,
                "max_x": pool.zone_max_x,
                "max_y": pool.zone_max_y,
            },
            "rate_per_tick": pool.rate_per_tick,
            "cap": pool.cap,
            "enabled": pool.enabled,
            "genome": genome_b64,
        },
    }


async def _owned_pool(db: AsyncSession, pool_id: uuid.UUID, user: User) -> SpawnPool:
    pool = await db.get(SpawnPool, pool_id)
    if pool is None or pool.owner_id != user.id:
        raise HTTPException(status.HTTP_404_NOT_FOUND, "spawn pool not found")
    return pool


@router.get("", response_model=list[SpawnPoolOut])
async def list_pools(
    current: User = Depends(get_current_user),
    db: AsyncSession = Depends(get_session),
) -> list[SpawnPoolOut]:
    result = await db.execute(
        select(SpawnPool)
        .where(SpawnPool.owner_id == current.id)
        .order_by(SpawnPool.created_at.desc())
    )
    return [SpawnPoolOut.model_validate(p) for p in result.scalars().all()]


@router.post(
    "",
    response_model=SpawnPoolOut,
    status_code=status.HTTP_201_CREATED,
    dependencies=[rate_limiter(settings.rate_limit_command)],
)
async def create_pool(
    body: SpawnPoolCreate,
    current: User = Depends(get_current_user),
    db: AsyncSession = Depends(get_session),
) -> SpawnPoolOut:
    _validate_zone(body.zone)
    _enforce_limits(body.rate_per_tick, body.cap)

    genome = await db.get(Genome, body.genome_id)
    if genome is None or genome.owner_id != current.id:
        raise HTTPException(status.HTTP_404_NOT_FOUND, "genome not found")
    validation = genome_service.validate_genome(genome.raw_bytes, settings)
    if not validation.valid:
        raise HTTPException(status.HTTP_422_UNPROCESSABLE_ENTITY, validation.error)

    # Per-user pool count cap.
    count = await db.scalar(
        select(func.count()).select_from(SpawnPool).where(SpawnPool.owner_id == current.id)
    )
    if count is not None and count >= settings.max_pools_per_user:
        raise HTTPException(
            status.HTTP_409_CONFLICT,
            f"spawn pool limit reached ({settings.max_pools_per_user})",
        )

    pool = SpawnPool(
        owner_id=current.id,
        genome_id=genome.id,
        world_id=settings.world_id,
        zone_min_x=body.zone.min_x,
        zone_min_y=body.zone.min_y,
        zone_max_x=body.zone.max_x,
        zone_max_y=body.zone.max_y,
        rate_per_tick=body.rate_per_tick,
        cap=body.cap,
        enabled=body.enabled,
    )
    db.add(pool)
    await db.commit()
    await db.refresh(pool)

    await world_service.send_command(await _pool_command(db, pool, "add_spawn_pool"), await_ack=False)
    return SpawnPoolOut.model_validate(pool)


@router.get("/{pool_id}", response_model=SpawnPoolOut)
async def get_pool(
    pool_id: uuid.UUID,
    current: User = Depends(get_current_user),
    db: AsyncSession = Depends(get_session),
) -> SpawnPoolOut:
    return SpawnPoolOut.model_validate(await _owned_pool(db, pool_id, current))


@router.patch(
    "/{pool_id}",
    response_model=SpawnPoolOut,
    dependencies=[rate_limiter(settings.rate_limit_command)],
)
async def update_pool(
    pool_id: uuid.UUID,
    body: SpawnPoolUpdate,
    current: User = Depends(get_current_user),
    db: AsyncSession = Depends(get_session),
) -> SpawnPoolOut:
    pool = await _owned_pool(db, pool_id, current)
    if body.zone is not None:
        _validate_zone(body.zone)
        pool.zone_min_x, pool.zone_min_y = body.zone.min_x, body.zone.min_y
        pool.zone_max_x, pool.zone_max_y = body.zone.max_x, body.zone.max_y
    if body.rate_per_tick is not None:
        _enforce_limits(body.rate_per_tick, pool.cap)
        pool.rate_per_tick = body.rate_per_tick
    if body.cap is not None:
        _enforce_limits(pool.rate_per_tick, body.cap)
        pool.cap = body.cap
    if body.enabled is not None:
        pool.enabled = body.enabled
    await db.commit()
    await db.refresh(pool)

    await world_service.send_command(await _pool_command(db, pool, "update_spawn_pool"), await_ack=False)
    return SpawnPoolOut.model_validate(pool)


@router.delete(
    "/{pool_id}",
    status_code=status.HTTP_204_NO_CONTENT,
    dependencies=[rate_limiter(settings.rate_limit_command)],
)
async def delete_pool(
    pool_id: uuid.UUID,
    current: User = Depends(get_current_user),
    db: AsyncSession = Depends(get_session),
):
    pool = await _owned_pool(db, pool_id, current)
    pool_id_str = str(pool.id)
    await db.delete(pool)
    await db.commit()
    await world_service.send_command(
        {"cmd": "remove_spawn_pool", "pool_id": pool_id_str}, await_ack=False
    )
    from fastapi import Response

    return Response(status_code=status.HTTP_204_NO_CONTENT)


@router.post(
    "/{pool_id}/seed",
    response_model=SpawnPoolOut,
    dependencies=[rate_limiter(settings.rate_limit_command)],
)
async def seed_pool(
    pool_id: uuid.UUID,
    count: int = Query(default=1, ge=1, le=200),
    current: User = Depends(get_current_user),
    db: AsyncSession = Depends(get_session),
) -> SpawnPoolOut:
    pool = await _owned_pool(db, pool_id, current)
    await world_service.send_command(
        {"cmd": "seed_now", "pool_id": str(pool.id), "count": count}, await_ack=False
    )
    return SpawnPoolOut.model_validate(pool)
