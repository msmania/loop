from __future__ import annotations

import base64
import json
import uuid

import pytest
from sqlalchemy import select

from config import settings
from db.redis import get_redis
from models.entity import Entity
from models.lineage import LeaderboardSnapshot, LineageEdge
from models.spawn_pool import SpawnPool
from services import lineage_service
from services.engine_bridge import bridge
from services.genome_service import generate_random_genome
from services.leaderboard_updater import updater


async def _create_genome(client, auth_headers) -> str:
    raw = base64.b64encode(generate_random_genome()).decode()
    resp = await client.post(
        "/genomes",
        headers=auth_headers,
        json={"name": "g", "description": None, "raw_bytes": raw},
    )
    assert resp.status_code == 201, resp.text
    return resp.json()["id"]


# --------------------------------------------------------------------------- #
# Spawn pools
# --------------------------------------------------------------------------- #
@pytest.mark.asyncio
async def test_create_spawn_pool_persists_and_publishes(client, auth_headers, db):
    genome_id = await _create_genome(client, auth_headers)

    # Capture the engine command published to the commands channel.
    redis = get_redis()
    pubsub = redis.pubsub()
    await pubsub.subscribe(settings.commands_channel)

    resp = await client.post(
        "/spawn-pools",
        headers=auth_headers,
        json={
            "genome_id": genome_id,
            "zone": {"min_x": 0, "min_y": 0, "max_x": 20, "max_y": 20},
            "rate_per_tick": 0.5,
            "cap": 50,
        },
    )
    assert resp.status_code == 201, resp.text
    pool_id = resp.json()["id"]

    # A pool row exists in Postgres.
    pool = await db.get(SpawnPool, uuid.UUID(pool_id))
    assert pool is not None and pool.rate_per_tick == 0.5

    # An add_spawn_pool command reached the engine channel.
    found = None
    for _ in range(5):
        msg = await pubsub.get_message(timeout=1.0, ignore_subscribe_messages=True)
        if msg and msg.get("type") == "message":
            found = json.loads(msg["data"])
            break
    await pubsub.aclose()
    assert found is not None
    assert found["cmd"] == "add_spawn_pool"
    assert found["pool"]["id"] == pool_id


@pytest.mark.asyncio
async def test_spawn_pool_rejects_out_of_bounds_zone(client, auth_headers):
    genome_id = await _create_genome(client, auth_headers)
    resp = await client.post(
        "/spawn-pools",
        headers=auth_headers,
        json={
            "genome_id": genome_id,
            "zone": {"min_x": 0, "min_y": 0, "max_x": 9999, "max_y": 20},
        },
    )
    assert resp.status_code == 422


@pytest.mark.asyncio
async def test_spawn_pool_idor(client, auth_headers, second_headers):
    """User B cannot see, modify, or delete user A's pool."""
    genome_id = await _create_genome(client, auth_headers)
    resp = await client.post(
        "/spawn-pools",
        headers=auth_headers,
        json={"genome_id": genome_id, "zone": {"min_x": 0, "min_y": 0, "max_x": 10, "max_y": 10}},
    )
    pool_id = resp.json()["id"]

    assert (await client.get(f"/spawn-pools/{pool_id}", headers=second_headers)).status_code == 404
    assert (
        await client.patch(
            f"/spawn-pools/{pool_id}", headers=second_headers, json={"enabled": False}
        )
    ).status_code == 404
    assert (
        await client.delete(f"/spawn-pools/{pool_id}", headers=second_headers)
    ).status_code == 404


# --------------------------------------------------------------------------- #
# Engine bridge: event-driven lineage projection
# --------------------------------------------------------------------------- #
@pytest.mark.asyncio
async def test_bridge_projects_births_and_deaths(db):
    parent = Entity(id=uuid.uuid4(), generation=0, born_tick=0, alive=True, traits_snapshot={})
    db.add(parent)
    await db.flush()
    await lineage_service.insert_edges(db, parent.id)
    await db.commit()

    child_id = str(uuid.uuid4())
    await bridge._handle_events(
        {
            "type": "events",
            "tick": 5,
            "events": [
                {
                    "k": "birth",
                    "id": child_id,
                    "parentA": str(parent.id),
                    "parentB": None,
                    "gen": 1,
                    "owner": None,
                    "diet": "herbivore",
                },
                {"k": "combat", "a": child_id, "b": str(parent.id)},
            ],
        }
    )

    child = await db.get(Entity, uuid.UUID(child_id))
    assert child is not None
    assert child.generation == 1
    assert child.parent_a_id == parent.id
    assert child.born_tick == 5
    assert child.traits_snapshot.get("diet") == "herbivore"

    depth = (
        await db.execute(
            select(LineageEdge.depth).where(
                LineageEdge.ancestor_id == parent.id,
                LineageEdge.descendant_id == uuid.UUID(child_id),
            )
        )
    ).scalar_one()
    assert depth == 1

    await bridge._handle_events(
        {"type": "events", "tick": 9, "events": [{"k": "death", "id": child_id, "cause": "combat"}]}
    )
    db.expire_all()
    child = await db.get(Entity, uuid.UUID(child_id))
    assert child.alive is False
    assert child.death_tick == 9
    assert child.cause_of_death == "combat"


@pytest.mark.asyncio
async def test_bridge_stats_persisted_to_mongo():
    from db.mongo import tick_stats

    await bridge._handle_stats(
        {"type": "stats", "tick": 3, "alive": 42, "births": 1, "deaths": 0}
    )
    doc = await tick_stats().find_one({"tick": 3})
    assert doc is not None and doc["alive"] == 42


# --------------------------------------------------------------------------- #
# Leaderboard updater (engine current_tick key)
# --------------------------------------------------------------------------- #
@pytest.mark.asyncio
async def test_leaderboard_updater_and_route(client, db, test_user):
    user_id = uuid.UUID(test_user["user"]["id"])
    db.add(
        Entity(
            id=uuid.uuid4(),
            owner_id=user_id,
            generation=2,
            born_tick=0,
            alive=True,
            traits_snapshot={"diet": "herbivore"},
        )
    )
    await db.commit()

    await get_redis().set(settings.current_tick_key, "100")
    updater._last_bucket = -1
    await updater._maybe_update()

    snapshots = (await db.execute(select(LeaderboardSnapshot))).scalars().all()
    assert len(snapshots) == 1
    assert snapshots[0].generations_deep == 2

    resp = await client.get("/leaderboard")
    assert resp.status_code == 200
    board = resp.json()
    assert board and board[0]["username"] == "tester"
