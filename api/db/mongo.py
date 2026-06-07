"""Async MongoDB client (motor) and collection accessors."""

from __future__ import annotations

from motor.motor_asyncio import AsyncIOMotorClient, AsyncIOMotorCollection, AsyncIOMotorDatabase
import pymongo

from config import settings

_client: AsyncIOMotorClient | None = None


def get_client() -> AsyncIOMotorClient:
    global _client
    if _client is None:
        _client = AsyncIOMotorClient(settings.mongo_url)
    return _client


def set_client(client: AsyncIOMotorClient) -> None:
    """Override the client (used by tests to inject a mock)."""
    global _client
    _client = client


def get_db() -> AsyncIOMotorDatabase:
    return get_client()[settings.mongo_db]


def tick_stats() -> AsyncIOMotorCollection:
    """Per-tick population telemetry (time series for charts)."""
    return get_db()["tick_stats"]


def world_events() -> AsyncIOMotorCollection:
    """Sampled interaction/lifecycle events for replay/debugging."""
    return get_db()["world_events"]


async def ensure_indexes() -> None:
    """Create the indexes described in the schema, including TTL indexes."""
    await tick_stats().create_index([("tick", pymongo.DESCENDING)])
    # TTL: drop stats after 7 days.
    await tick_stats().create_index("ts", expireAfterSeconds=7 * 24 * 3600)

    await world_events().create_index([("tick", pymongo.DESCENDING)])
    # TTL: drop sampled events after 1 day.
    await world_events().create_index("ts", expireAfterSeconds=24 * 3600)


async def close_client() -> None:
    global _client
    if _client is not None:
        _client.close()
        _client = None
