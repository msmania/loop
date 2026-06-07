"""rename genomes.num_blocks -> gene_count (variable-length genome)

Revision ID: 0003_genome_gene_count
Revises: 0002_spawn_pools_admin
Create Date: 2026-06-07
"""

from typing import Sequence, Union

from alembic import op

revision: str = "0003_genome_gene_count"
down_revision: Union[str, None] = "0002_spawn_pools_admin"
branch_labels: Union[str, Sequence[str], None] = None
depends_on: Union[str, Sequence[str], None] = None


def upgrade() -> None:
    with op.batch_alter_table("genomes") as batch:
        batch.alter_column("num_blocks", new_column_name="gene_count")


def downgrade() -> None:
    with op.batch_alter_table("genomes") as batch:
        batch.alter_column("gene_count", new_column_name="num_blocks")
