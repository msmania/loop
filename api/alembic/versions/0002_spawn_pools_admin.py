"""spawn pools + admin flag

Revision ID: 0002_spawn_pools_admin
Revises: 0001_initial
Create Date: 2026-06-06
"""

from typing import Sequence, Union

import sqlalchemy as sa
from alembic import op
from sqlalchemy.dialects import postgresql

revision: str = "0002_spawn_pools_admin"
down_revision: Union[str, None] = "0001_initial"
branch_labels: Union[str, Sequence[str], None] = None
depends_on: Union[str, Sequence[str], None] = None

UUID = postgresql.UUID(as_uuid=True)


def upgrade() -> None:
    op.add_column(
        "users",
        sa.Column(
            "is_admin", sa.Boolean(), nullable=False, server_default=sa.text("false")
        ),
    )

    op.create_table(
        "spawn_pools",
        sa.Column(
            "id", UUID, primary_key=True, server_default=sa.text("gen_random_uuid()")
        ),
        sa.Column(
            "owner_id",
            UUID,
            sa.ForeignKey("users.id", ondelete="CASCADE"),
            nullable=False,
        ),
        sa.Column(
            "genome_id",
            UUID,
            sa.ForeignKey("genomes.id", ondelete="CASCADE"),
            nullable=False,
        ),
        sa.Column("world_id", sa.String(32), nullable=False, server_default="main"),
        sa.Column("zone_min_x", sa.Float(), nullable=False),
        sa.Column("zone_min_y", sa.Float(), nullable=False),
        sa.Column("zone_max_x", sa.Float(), nullable=False),
        sa.Column("zone_max_y", sa.Float(), nullable=False),
        sa.Column("rate_per_tick", sa.Float(), nullable=False, server_default="0.1"),
        sa.Column("cap", sa.Integer(), nullable=False, server_default="100"),
        sa.Column(
            "enabled", sa.Boolean(), nullable=False, server_default=sa.text("true")
        ),
        sa.Column(
            "created_at",
            sa.DateTime(timezone=True),
            server_default=sa.text("now()"),
            nullable=False,
        ),
    )
    op.create_index("ix_spawn_pools_owner_id", "spawn_pools", ["owner_id"])


def downgrade() -> None:
    op.drop_index("ix_spawn_pools_owner_id", "spawn_pools")
    op.drop_table("spawn_pools")
    op.drop_column("users", "is_admin")
