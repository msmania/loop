"""Closure-table lineage operations: edge writes and tree/stat reads.

Edges are expanded in Python (rather than a recursive SQL statement) so the same
code path works identically on PostgreSQL and on the SQLite test database, and so
shared ancestors between two parents are de-duplicated before insertion (the
closure table's composite PK forbids duplicate ancestor/descendant pairs).
"""

from __future__ import annotations

import uuid
from collections import Counter

from sqlalchemy import select
from sqlalchemy.ext.asyncio import AsyncSession

from models.entity import Entity
from models.lineage import LineageEdge
from schemas.lineage import LineageStats


async def insert_edges(
    db: AsyncSession,
    entity_id: uuid.UUID,
    parent_a_id: uuid.UUID | None = None,
    parent_b_id: uuid.UUID | None = None,
) -> None:
    """Insert all closure edges for a newly born entity.

    Adds the depth-0 self edge plus, for every ancestor of each parent, an edge
    ``(ancestor, entity, depth+1)``. Shared ancestors collapse to their minimum
    depth. The caller owns the surrounding transaction (commit afterwards) so
    that the entity row and its edges are written atomically.
    """
    # ancestor_id -> depth for this descendant (entity_id).
    depths: dict[uuid.UUID, int] = {entity_id: 0}

    for parent_id in (parent_a_id, parent_b_id):
        if parent_id is None:
            continue
        result = await db.execute(
            select(LineageEdge.ancestor_id, LineageEdge.depth).where(
                LineageEdge.descendant_id == parent_id
            )
        )
        for ancestor_id, depth in result.all():
            new_depth = depth + 1
            if ancestor_id not in depths or new_depth < depths[ancestor_id]:
                depths[ancestor_id] = new_depth

    depths[entity_id] = 0  # ensure the self edge stays at depth 0

    for ancestor_id, depth in depths.items():
        db.add(
            LineageEdge(
                ancestor_id=ancestor_id,
                descendant_id=entity_id,
                depth=depth,
            )
        )
    await db.flush()


async def get_ancestors(db: AsyncSession, entity_id: uuid.UUID) -> list[Entity]:
    result = await db.execute(
        select(Entity)
        .join(LineageEdge, LineageEdge.ancestor_id == Entity.id)
        .where(LineageEdge.descendant_id == entity_id, LineageEdge.depth > 0)
        .order_by(LineageEdge.depth.asc())
    )
    return list(result.scalars().all())


async def get_descendants(db: AsyncSession, entity_id: uuid.UUID) -> list[Entity]:
    result = await db.execute(
        select(Entity)
        .join(LineageEdge, LineageEdge.descendant_id == Entity.id)
        .where(LineageEdge.ancestor_id == entity_id, LineageEdge.depth > 0)
        .order_by(LineageEdge.depth.asc())
    )
    return list(result.scalars().all())


async def get_tree(
    db: AsyncSession, entity_id: uuid.UUID, max_depth: int = 10
) -> dict | None:
    """Return a nested descendant tree rooted at ``entity_id``.

    The tree is built from direct parent pointers among the descendant set, so
    each entity appears once (attached to its first present parent, preferring
    parent A).
    """
    root = await db.get(Entity, entity_id)
    if root is None:
        return None

    # Descendant ids within max_depth.
    result = await db.execute(
        select(LineageEdge.descendant_id, LineageEdge.depth).where(
            LineageEdge.ancestor_id == entity_id,
            LineageEdge.depth > 0,
            LineageEdge.depth <= max_depth,
        )
    )
    descendant_ids = [row[0] for row in result.all()]

    nodes: dict[uuid.UUID, Entity] = {root.id: root}
    if descendant_ids:
        res2 = await db.execute(select(Entity).where(Entity.id.in_(descendant_ids)))
        for e in res2.scalars().all():
            nodes[e.id] = e

    # Build child adjacency, attaching each entity to one parent present in set.
    children: dict[uuid.UUID, list[uuid.UUID]] = {nid: [] for nid in nodes}
    for nid, e in nodes.items():
        if nid == root.id:
            continue
        parent = None
        if e.parent_a_id in nodes:
            parent = e.parent_a_id
        elif e.parent_b_id in nodes:
            parent = e.parent_b_id
        if parent is not None:
            children[parent].append(nid)

    from schemas.entity import EntityOut

    def build(node_id: uuid.UUID, depth: int) -> dict:
        e = nodes[node_id]
        node = {"entity": EntityOut.model_validate(e).model_dump(), "children": []}
        if depth < max_depth:
            for child_id in children.get(node_id, []):
                node["children"].append(build(child_id, depth + 1))
        return node

    return build(root.id, 0)


async def get_stats(db: AsyncSession, entity_id: uuid.UUID) -> LineageStats:
    result = await db.execute(
        select(Entity, LineageEdge.depth)
        .join(LineageEdge, LineageEdge.descendant_id == Entity.id)
        .where(LineageEdge.ancestor_id == entity_id, LineageEdge.depth > 0)
    )
    rows = result.all()

    total = len(rows)
    alive = sum(1 for e, _ in rows if e.alive)
    generations_deep = max((depth for _, depth in rows), default=0)

    lifespans = [
        e.death_tick - e.born_tick
        for e, _ in rows
        if e.death_tick is not None
    ]
    avg_lifespan = (sum(lifespans) / len(lifespans)) if lifespans else 0.0

    diet_counter: Counter[str] = Counter()
    for e, _ in rows:
        diet = (e.traits_snapshot or {}).get("diet")
        if isinstance(diet, str) and diet:
            diet_counter[diet] += 1
    dominant_diet = diet_counter.most_common(1)[0][0] if diet_counter else None

    return LineageStats(
        total_descendants=total,
        alive_descendants=alive,
        generations_deep=generations_deep,
        avg_lifespan_ticks=avg_lifespan,
        dominant_diet=dominant_diet,
    )
