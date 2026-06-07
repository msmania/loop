"""initial schema

Revision ID: 0001_initial
Revises:
Create Date: 2026-06-06
"""

from typing import Sequence, Union

import sqlalchemy as sa
from alembic import op
from sqlalchemy.dialects import postgresql

revision: str = "0001_initial"
down_revision: Union[str, None] = None
branch_labels: Union[str, Sequence[str], None] = None
depends_on: Union[str, Sequence[str], None] = None

UUID = postgresql.UUID(as_uuid=True)


def upgrade() -> None:
    # gen_random_uuid() lives in pgcrypto on Postgres < 13; create it idempotently.
    op.execute("CREATE EXTENSION IF NOT EXISTS pgcrypto")

    op.create_table(
        "users",
        sa.Column(
            "id", UUID, primary_key=True, server_default=sa.text("gen_random_uuid()")
        ),
        sa.Column("username", sa.String(32), nullable=False, unique=True),
        sa.Column("email", sa.String(255), nullable=False, unique=True),
        sa.Column("password_hash", sa.Text(), nullable=False),
        sa.Column(
            "created_at",
            sa.DateTime(timezone=True),
            server_default=sa.text("now()"),
            nullable=False,
        ),
        sa.Column(
            "updated_at",
            sa.DateTime(timezone=True),
            server_default=sa.text("now()"),
            nullable=False,
        ),
    )

    op.create_table(
        "genomes",
        sa.Column(
            "id", UUID, primary_key=True, server_default=sa.text("gen_random_uuid()")
        ),
        sa.Column(
            "owner_id",
            UUID,
            sa.ForeignKey("users.id", ondelete="CASCADE"),
            nullable=True,
        ),
        sa.Column("name", sa.String(64), nullable=False),
        sa.Column("description", sa.Text(), nullable=True),
        sa.Column("raw_bytes", sa.LargeBinary(), nullable=False),
        sa.Column("genome_size", sa.Integer(), nullable=False),
        sa.Column("num_blocks", sa.Integer(), nullable=False),
        sa.Column(
            "created_at",
            sa.DateTime(timezone=True),
            server_default=sa.text("now()"),
            nullable=False,
        ),
    )

    op.create_table(
        "entities",
        sa.Column("id", UUID, primary_key=True),
        sa.Column(
            "owner_id",
            UUID,
            sa.ForeignKey("users.id", ondelete="SET NULL"),
            nullable=True,
        ),
        sa.Column(
            "genome_id",
            UUID,
            sa.ForeignKey("genomes.id", ondelete="SET NULL"),
            nullable=True,
        ),
        sa.Column(
            "parent_a_id", UUID, sa.ForeignKey("entities.id"), nullable=True
        ),
        sa.Column(
            "parent_b_id", UUID, sa.ForeignKey("entities.id"), nullable=True
        ),
        sa.Column("name", sa.String(64), nullable=True),
        sa.Column("born_tick", sa.BigInteger(), nullable=False, server_default="0"),
        sa.Column("death_tick", sa.BigInteger(), nullable=True),
        sa.Column("cause_of_death", sa.String(64), nullable=True),
        sa.Column(
            "alive", sa.Boolean(), nullable=False, server_default=sa.text("true")
        ),
        sa.Column("generation", sa.Integer(), nullable=False, server_default="0"),
        sa.Column(
            "traits_snapshot",
            postgresql.JSONB(),
            nullable=False,
            server_default=sa.text("'{}'::jsonb"),
        ),
        sa.Column(
            "created_at",
            sa.DateTime(timezone=True),
            server_default=sa.text("now()"),
            nullable=False,
        ),
    )

    op.create_table(
        "lineage_edges",
        sa.Column(
            "ancestor_id",
            UUID,
            sa.ForeignKey("entities.id", ondelete="CASCADE"),
            primary_key=True,
        ),
        sa.Column(
            "descendant_id",
            UUID,
            sa.ForeignKey("entities.id", ondelete="CASCADE"),
            primary_key=True,
        ),
        sa.Column("depth", sa.Integer(), nullable=False),
    )
    op.create_index(
        "ix_lineage_edges_descendant_id", "lineage_edges", ["descendant_id"]
    )
    op.create_index(
        "ix_lineage_edges_ancestor_id", "lineage_edges", ["ancestor_id"]
    )

    op.create_table(
        "leaderboard_snapshots",
        sa.Column(
            "id", UUID, primary_key=True, server_default=sa.text("gen_random_uuid()")
        ),
        sa.Column("snapshot_tick", sa.BigInteger(), nullable=False),
        sa.Column(
            "owner_id",
            UUID,
            sa.ForeignKey("users.id", ondelete="CASCADE"),
            nullable=False,
        ),
        sa.Column("username", sa.String(32), nullable=False),
        sa.Column(
            "total_descendants", sa.Integer(), nullable=False, server_default="0"
        ),
        sa.Column(
            "longest_lived_ticks",
            sa.BigInteger(),
            nullable=False,
            server_default="0",
        ),
        sa.Column(
            "generations_deep", sa.Integer(), nullable=False, server_default="0"
        ),
        sa.Column("dominant_diet", sa.String(16), nullable=True),
        sa.Column(
            "snapshot_at",
            sa.DateTime(timezone=True),
            server_default=sa.text("now()"),
            nullable=False,
        ),
    )
    # Name + columns match the ORM Index so --autogenerate round-trips cleanly.
    op.create_index(
        "ix_leaderboard_tick_total",
        "leaderboard_snapshots",
        ["snapshot_tick", "total_descendants"],
    )


def downgrade() -> None:
    op.drop_index("ix_leaderboard_tick_total", "leaderboard_snapshots")
    op.drop_table("leaderboard_snapshots")
    op.drop_index("ix_lineage_edges_ancestor_id", "lineage_edges")
    op.drop_index("ix_lineage_edges_descendant_id", "lineage_edges")
    op.drop_table("lineage_edges")
    op.drop_table("entities")
    op.drop_table("genomes")
    op.drop_table("users")
