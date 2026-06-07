from __future__ import annotations

import uuid
from datetime import datetime

from pydantic import BaseModel, ConfigDict, Field


class EntityOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    id: uuid.UUID
    owner_id: uuid.UUID | None
    genome_id: uuid.UUID | None
    parent_a_id: uuid.UUID | None
    parent_b_id: uuid.UUID | None
    name: str | None
    born_tick: int
    death_tick: int | None
    cause_of_death: str | None
    alive: bool
    generation: int
    traits_snapshot: dict
    created_at: datetime


class EntityDetail(EntityOut):
    """Entity plus freshly decoded traits from its genome."""

    traits: dict = Field(default_factory=dict)


class EntityGenomeOut(BaseModel):
    raw_bytes: str
    traits: dict


class EntityMineItem(EntityOut):
    total_descendants: int = 0
    alive_descendants: int = 0
    generations_deep: int = 0
