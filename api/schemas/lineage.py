from __future__ import annotations

from pydantic import BaseModel

from schemas.entity import EntityOut


class LineageStats(BaseModel):
    total_descendants: int
    alive_descendants: int
    generations_deep: int
    avg_lifespan_ticks: float
    dominant_diet: str | None


class LineageNode(BaseModel):
    entity: EntityOut
    children: list["LineageNode"] = []


LineageNode.model_rebuild()


class LeaderboardEntry(BaseModel):
    owner_id: str
    username: str
    total_descendants: int
    longest_lived_ticks: int
    generations_deep: int
    dominant_diet: str | None
    snapshot_tick: int
