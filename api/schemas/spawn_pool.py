from __future__ import annotations

import uuid
from datetime import datetime

from pydantic import BaseModel, ConfigDict, Field, model_validator


class ZoneSchema(BaseModel):
    min_x: float
    min_y: float
    max_x: float
    max_y: float

    @model_validator(mode="after")
    def _ordered(self) -> "ZoneSchema":
        if self.max_x < self.min_x or self.max_y < self.min_y:
            raise ValueError("zone max must be >= min on each axis")
        return self


class SpawnPoolCreate(BaseModel):
    genome_id: uuid.UUID
    zone: ZoneSchema
    rate_per_tick: float = Field(default=0.1, ge=0.0)
    cap: int = Field(default=100, ge=0)
    enabled: bool = True


class SpawnPoolUpdate(BaseModel):
    """Partial update; omitted fields are left unchanged."""

    zone: ZoneSchema | None = None
    rate_per_tick: float | None = Field(default=None, ge=0.0)
    cap: int | None = Field(default=None, ge=0)
    enabled: bool | None = None


class SpawnPoolOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    id: uuid.UUID
    owner_id: uuid.UUID
    genome_id: uuid.UUID
    world_id: str
    zone_min_x: float
    zone_min_y: float
    zone_max_x: float
    zone_max_y: float
    rate_per_tick: float
    cap: int
    enabled: bool
    created_at: datetime
