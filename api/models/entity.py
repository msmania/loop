from __future__ import annotations

import uuid
from datetime import datetime, timezone

from sqlalchemy import (
    BigInteger,
    Boolean,
    DateTime,
    ForeignKey,
    Integer,
    String,
    func,
)
from sqlalchemy.dialects.postgresql import JSONB
from sqlalchemy.orm import Mapped, mapped_column
from sqlalchemy.types import JSON

from db.postgres import Base


def _utcnow() -> datetime:
    return datetime.now(timezone.utc)


# JSONB on Postgres, generic JSON elsewhere (tests on SQLite).
JSONType = JSON().with_variant(JSONB, "postgresql")


class Entity(Base):
    __tablename__ = "entities"

    # IDs are generated server-side (by the API or the Go engine), never by the DB.
    id: Mapped[uuid.UUID] = mapped_column(primary_key=True, default=uuid.uuid4)
    owner_id: Mapped[uuid.UUID | None] = mapped_column(
        ForeignKey("users.id", ondelete="SET NULL"), nullable=True
    )
    genome_id: Mapped[uuid.UUID | None] = mapped_column(
        ForeignKey("genomes.id", ondelete="SET NULL"), nullable=True
    )
    parent_a_id: Mapped[uuid.UUID | None] = mapped_column(
        ForeignKey("entities.id"), nullable=True
    )
    parent_b_id: Mapped[uuid.UUID | None] = mapped_column(
        ForeignKey("entities.id"), nullable=True
    )
    name: Mapped[str | None] = mapped_column(String(64), nullable=True)
    born_tick: Mapped[int] = mapped_column(BigInteger, nullable=False, default=0)
    death_tick: Mapped[int | None] = mapped_column(BigInteger, nullable=True)
    cause_of_death: Mapped[str | None] = mapped_column(String(64), nullable=True)
    alive: Mapped[bool] = mapped_column(Boolean, nullable=False, default=True)
    generation: Mapped[int] = mapped_column(Integer, nullable=False, default=0)
    traits_snapshot: Mapped[dict] = mapped_column(
        JSONType, nullable=False, default=dict
    )
    created_at: Mapped[datetime] = mapped_column(
        DateTime(timezone=True), default=_utcnow, server_default=func.now()
    )
