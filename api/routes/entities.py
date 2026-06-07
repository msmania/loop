"""Entity routes: listing, detail, and genome access.

Entities are no longer placed directly; they enter the shared world through
spawn pools (see routes/spawn_pools.py). These routes are read-only projections
of the engine-driven population.
"""

from __future__ import annotations

import base64
import uuid

from fastapi import APIRouter, Depends, HTTPException, Query, status
from sqlalchemy import select
from sqlalchemy.ext.asyncio import AsyncSession

from db.postgres import get_session
from middleware.auth import get_current_user
from models.entity import Entity
from models.genome import Genome
from models.user import User
from schemas.entity import (
    EntityDetail,
    EntityGenomeOut,
    EntityMineItem,
)
from services import genome_service, lineage_service

router = APIRouter(prefix="/entities", tags=["entities"])


async def _decode_entity_traits(db: AsyncSession, entity: Entity) -> dict:
    if entity.genome_id is None:
        return {}
    genome = await db.get(Genome, entity.genome_id)
    if genome is None:
        return {}
    try:
        return genome_service.decode_traits(genome.raw_bytes)
    except ValueError:
        return {}


@router.get("/mine", response_model=list[EntityMineItem])
async def my_entities(
    alive_only: bool = False,
    limit: int = Query(default=50, ge=1, le=200),
    offset: int = Query(default=0, ge=0),
    current: User = Depends(get_current_user),
    db: AsyncSession = Depends(get_session),
) -> list[EntityMineItem]:
    stmt = select(Entity).where(Entity.owner_id == current.id)
    if alive_only:
        stmt = stmt.where(Entity.alive.is_(True))
    stmt = stmt.order_by(Entity.created_at.desc()).limit(limit).offset(offset)

    result = await db.execute(stmt)
    entities = list(result.scalars().all())

    items: list[EntityMineItem] = []
    for e in entities:
        stats = await lineage_service.get_stats(db, e.id)
        item = EntityMineItem.model_validate(e)
        item.total_descendants = stats.total_descendants
        item.alive_descendants = stats.alive_descendants
        item.generations_deep = stats.generations_deep
        items.append(item)
    return items


@router.get("/{entity_id}", response_model=EntityDetail)
async def get_entity(
    entity_id: uuid.UUID,
    db: AsyncSession = Depends(get_session),
) -> EntityDetail:
    entity = await db.get(Entity, entity_id)
    if entity is None:
        raise HTTPException(status.HTTP_404_NOT_FOUND, "entity not found")
    detail = EntityDetail.model_validate(entity)
    detail.traits = await _decode_entity_traits(db, entity)
    return detail


@router.get("/{entity_id}/genome", response_model=EntityGenomeOut)
async def entity_genome(
    entity_id: uuid.UUID,
    db: AsyncSession = Depends(get_session),
) -> EntityGenomeOut:
    entity = await db.get(Entity, entity_id)
    if entity is None:
        raise HTTPException(status.HTTP_404_NOT_FOUND, "entity not found")
    if entity.genome_id is None:
        raise HTTPException(status.HTTP_404_NOT_FOUND, "entity has no genome")
    genome = await db.get(Genome, entity.genome_id)
    if genome is None:
        raise HTTPException(status.HTTP_404_NOT_FOUND, "genome not found")

    return EntityGenomeOut(
        raw_bytes=base64.b64encode(genome.raw_bytes).decode("ascii"),
        traits=genome_service.decode_traits(genome.raw_bytes),
    )
