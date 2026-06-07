"""Lineage routes (all public): tree, ancestors, descendants, stats."""

from __future__ import annotations

import uuid

from fastapi import APIRouter, Depends, HTTPException, Query, status
from sqlalchemy.ext.asyncio import AsyncSession

from db.postgres import get_session
from schemas.entity import EntityOut
from schemas.lineage import LineageNode, LineageStats
from services import lineage_service

router = APIRouter(prefix="/lineage", tags=["lineage"])


@router.get("/{entity_id}/tree", response_model=LineageNode)
async def tree(
    entity_id: uuid.UUID,
    max_depth: int = Query(default=10, ge=1, le=10),
    db: AsyncSession = Depends(get_session),
) -> dict:
    result = await lineage_service.get_tree(db, entity_id, max_depth=max_depth)
    if result is None:
        raise HTTPException(status.HTTP_404_NOT_FOUND, "entity not found")
    return result


@router.get("/{entity_id}/ancestors", response_model=list[EntityOut])
async def ancestors(
    entity_id: uuid.UUID,
    db: AsyncSession = Depends(get_session),
) -> list[EntityOut]:
    rows = await lineage_service.get_ancestors(db, entity_id)
    return [EntityOut.model_validate(e) for e in rows]


@router.get("/{entity_id}/descendants", response_model=list[EntityOut])
async def descendants(
    entity_id: uuid.UUID,
    db: AsyncSession = Depends(get_session),
) -> list[EntityOut]:
    rows = await lineage_service.get_descendants(db, entity_id)
    return [EntityOut.model_validate(e) for e in rows]


@router.get("/{entity_id}/stats", response_model=LineageStats)
async def stats(
    entity_id: uuid.UUID,
    db: AsyncSession = Depends(get_session),
) -> LineageStats:
    return await lineage_service.get_stats(db, entity_id)
