from __future__ import annotations

import uuid

import pytest
from sqlalchemy import func, select

from models.entity import Entity
from models.lineage import LineageEdge
from services import lineage_service


async def _make_entity(db, *, generation=0, born=0, death=None, alive=True, traits=None,
                       pa=None, pb=None) -> Entity:
    e = Entity(
        id=uuid.uuid4(),
        generation=generation,
        born_tick=born,
        death_tick=death,
        alive=alive,
        traits_snapshot=traits or {},
        parent_a_id=pa,
        parent_b_id=pb,
    )
    db.add(e)
    await db.flush()
    return e


async def _edge_count(db, descendant_id) -> int:
    result = await db.execute(
        select(func.count())
        .select_from(LineageEdge)
        .where(LineageEdge.descendant_id == descendant_id)
    )
    return result.scalar_one()


@pytest.mark.asyncio
async def test_self_edge_only(db):
    e = await _make_entity(db)
    await lineage_service.insert_edges(db, e.id)
    await db.commit()
    assert await _edge_count(db, e.id) == 1  # only the self edge
    assert await lineage_service.get_ancestors(db, e.id) == []
    assert await lineage_service.get_descendants(db, e.id) == []


@pytest.mark.asyncio
async def test_parent_child_depth1(db):
    parent = await _make_entity(db, generation=0)
    await lineage_service.insert_edges(db, parent.id)
    child = await _make_entity(db, generation=1, pa=parent.id)
    await lineage_service.insert_edges(db, child.id, parent_a_id=parent.id)
    await db.commit()

    ancestors = await lineage_service.get_ancestors(db, child.id)
    assert [a.id for a in ancestors] == [parent.id]

    result = await db.execute(
        select(LineageEdge.depth).where(
            LineageEdge.ancestor_id == parent.id,
            LineageEdge.descendant_id == child.id,
        )
    )
    assert result.scalar_one() == 1


@pytest.mark.asyncio
async def test_grandparent_depth2(db):
    gp = await _make_entity(db, generation=0)
    await lineage_service.insert_edges(db, gp.id)
    parent = await _make_entity(db, generation=1, pa=gp.id)
    await lineage_service.insert_edges(db, parent.id, parent_a_id=gp.id)
    child = await _make_entity(db, generation=2, pa=parent.id)
    await lineage_service.insert_edges(db, child.id, parent_a_id=parent.id)
    await db.commit()

    # grandparent -> child edge at depth 2
    result = await db.execute(
        select(LineageEdge.depth).where(
            LineageEdge.ancestor_id == gp.id,
            LineageEdge.descendant_id == child.id,
        )
    )
    assert result.scalar_one() == 2


@pytest.mark.asyncio
async def test_get_ancestors_order(db):
    gp = await _make_entity(db)
    await lineage_service.insert_edges(db, gp.id)
    parent = await _make_entity(db, generation=1, pa=gp.id)
    await lineage_service.insert_edges(db, parent.id, parent_a_id=gp.id)
    child = await _make_entity(db, generation=2, pa=parent.id)
    await lineage_service.insert_edges(db, child.id, parent_a_id=parent.id)
    await db.commit()

    ancestors = await lineage_service.get_ancestors(db, child.id)
    assert [a.id for a in ancestors] == [parent.id, gp.id]  # depth asc


@pytest.mark.asyncio
async def test_get_descendants_count(db):
    gp = await _make_entity(db)
    await lineage_service.insert_edges(db, gp.id)
    parent = await _make_entity(db, generation=1, pa=gp.id)
    await lineage_service.insert_edges(db, parent.id, parent_a_id=gp.id)
    child = await _make_entity(db, generation=2, pa=parent.id)
    await lineage_service.insert_edges(db, child.id, parent_a_id=parent.id)
    await db.commit()

    descendants = await lineage_service.get_descendants(db, gp.id)
    assert len(descendants) == 2


@pytest.mark.asyncio
async def test_get_stats(db):
    gp = await _make_entity(db, traits={"diet": "herbivore"})
    await lineage_service.insert_edges(db, gp.id)
    parent = await _make_entity(
        db, generation=1, pa=gp.id, death=50, born=10, traits={"diet": "herbivore"}
    )
    await lineage_service.insert_edges(db, parent.id, parent_a_id=gp.id)
    child = await _make_entity(
        db, generation=2, pa=parent.id, alive=True, traits={"diet": "carnivore"}
    )
    await lineage_service.insert_edges(db, child.id, parent_a_id=parent.id)
    await db.commit()

    stats = await lineage_service.get_stats(db, gp.id)
    assert stats.total_descendants == 2
    assert stats.generations_deep == 2
    assert stats.alive_descendants == 2
    assert stats.dominant_diet == "herbivore"
