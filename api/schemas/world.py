from __future__ import annotations

from pydantic import BaseModel, Field


class SpeedRequest(BaseModel):
    tick_rate: float = Field(gt=0, le=240, description="ticks per second")


class WorldStatus(BaseModel):
    """Live world status, read from the engine's status:state key."""

    world: str = "main"
    running: bool = False
    tick_rate: float = 0.0
    tick: int = 0
    entity_count: int = 0
    engine_connected: bool = False


class CommandResult(BaseModel):
    """Result of a world-control or spawn-pool command sent to the engine."""

    ok: bool
    acknowledged: bool = False  # whether the engine acked within the timeout
    status: WorldStatus | None = None
    error: str | None = None
