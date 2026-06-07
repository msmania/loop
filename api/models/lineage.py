from __future__ import annotations

import uuid
from datetime import datetime, timezone

from sqlalchemy import (
    BigInteger,
    DateTime,
    ForeignKey,
    Index,
    Integer,
    String,
    func,
)
from sqlalchemy.orm import Mapped, mapped_column

from db.postgres import Base


def _utcnow() -> datetime:
    return datetime.now(timezone.utc)


class LineageEdge(Base):
    """Closure-table edge linking every ancestor to every descendant."""

    __tablename__ = "lineage_edges"

    ancestor_id: Mapped[uuid.UUID] = mapped_column(
        ForeignKey("entities.id", ondelete="CASCADE"), primary_key=True
    )
    descendant_id: Mapped[uuid.UUID] = mapped_column(
        ForeignKey("entities.id", ondelete="CASCADE"), primary_key=True
    )
    depth: Mapped[int] = mapped_column(Integer, nullable=False)

    __table_args__ = (
        Index("ix_lineage_edges_descendant_id", "descendant_id"),
        Index("ix_lineage_edges_ancestor_id", "ancestor_id"),
    )


class LeaderboardSnapshot(Base):
    __tablename__ = "leaderboard_snapshots"

    id: Mapped[uuid.UUID] = mapped_column(primary_key=True, default=uuid.uuid4)
    snapshot_tick: Mapped[int] = mapped_column(BigInteger, nullable=False)
    owner_id: Mapped[uuid.UUID] = mapped_column(
        ForeignKey("users.id", ondelete="CASCADE"), nullable=False
    )
    username: Mapped[str] = mapped_column(String(32), nullable=False)
    total_descendants: Mapped[int] = mapped_column(Integer, nullable=False, default=0)
    longest_lived_ticks: Mapped[int] = mapped_column(
        BigInteger, nullable=False, default=0
    )
    generations_deep: Mapped[int] = mapped_column(Integer, nullable=False, default=0)
    dominant_diet: Mapped[str | None] = mapped_column(String(16), nullable=True)
    snapshot_at: Mapped[datetime] = mapped_column(
        DateTime(timezone=True), default=_utcnow, server_default=func.now()
    )

    # The exact "snapshot_tick DESC, total_descendants DESC" ordering is created
    # in the Alembic migration; a plain composite index suffices for the ORM.
    __table_args__ = (
        Index(
            "ix_leaderboard_tick_total",
            "snapshot_tick",
            "total_descendants",
        ),
    )
