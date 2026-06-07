from __future__ import annotations

import uuid
from datetime import datetime, timezone

from sqlalchemy import (
    Boolean,
    DateTime,
    Float,
    ForeignKey,
    Integer,
    String,
    func,
)
from sqlalchemy.orm import Mapped, mapped_column

from db.postgres import Base


def _utcnow() -> datetime:
    return datetime.now(timezone.utc)


class SpawnPool(Base):
    """A user-owned spawn zone that seeds founders carrying a genome template.

    Pools live in the single shared world; the engine holds the live runtime
    state, this row is the durable definition and the source the API replays to
    the engine on (re)connect.
    """

    __tablename__ = "spawn_pools"

    id: Mapped[uuid.UUID] = mapped_column(primary_key=True, default=uuid.uuid4)
    owner_id: Mapped[uuid.UUID] = mapped_column(
        ForeignKey("users.id", ondelete="CASCADE"), nullable=False, index=True
    )
    genome_id: Mapped[uuid.UUID] = mapped_column(
        ForeignKey("genomes.id", ondelete="CASCADE"), nullable=False
    )
    world_id: Mapped[str] = mapped_column(String(32), nullable=False, default="main")

    zone_min_x: Mapped[float] = mapped_column(Float, nullable=False)
    zone_min_y: Mapped[float] = mapped_column(Float, nullable=False)
    zone_max_x: Mapped[float] = mapped_column(Float, nullable=False)
    zone_max_y: Mapped[float] = mapped_column(Float, nullable=False)

    rate_per_tick: Mapped[float] = mapped_column(Float, nullable=False, default=0.1)
    cap: Mapped[int] = mapped_column(Integer, nullable=False, default=100)
    enabled: Mapped[bool] = mapped_column(
        Boolean, nullable=False, default=True, server_default="true"
    )
    created_at: Mapped[datetime] = mapped_column(
        DateTime(timezone=True), default=_utcnow, server_default=func.now()
    )
