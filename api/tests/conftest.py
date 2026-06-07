"""Shared test fixtures.

Environment is configured *before* importing the application so the settings
singleton, the async SQLAlchemy engine, and the cached traits config all bind to
the test configuration.
"""

from __future__ import annotations

import os
import pathlib

# --- configure environment before importing the app ------------------------- #
_REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
_TRAITS = _REPO_ROOT / "engine" / "config" / "traits.yaml"

os.environ.setdefault("DATABASE_URL", "sqlite+aiosqlite:////tmp/alife_test.db")
os.environ.setdefault("JWT_SECRET", "test-secret")
os.environ.setdefault("ENABLE_BACKGROUND_TASKS", "false")
os.environ.setdefault("TRAITS_CONFIG_PATH", str(_TRAITS))
os.environ.setdefault("REDIS_URL", "redis://localhost:6379")
os.environ.setdefault("MONGO_URL", "mongodb://localhost:27017")
# The test client speaks plain HTTP, so Secure cookies would be dropped.
os.environ.setdefault("COOKIE_SECURE", "false")

import fakeredis.aioredis  # noqa: E402
import pytest  # noqa: E402
import pytest_asyncio  # noqa: E402
from httpx import ASGITransport, AsyncClient  # noqa: E402
from mongomock_motor import AsyncMongoMockClient  # noqa: E402

import db.mongo as mongo_module  # noqa: E402
import db.redis as redis_module  # noqa: E402
import models  # noqa: E402,F401  (registers tables)
from db.postgres import Base, async_session_factory, get_engine  # noqa: E402
from main import app  # noqa: E402
from services import genome_service  # noqa: E402


@pytest_asyncio.fixture(autouse=True)
async def _reset_state():
    """Fresh schema + in-memory Redis/Mongo for every test."""
    # In-memory backends.
    redis_module.set_redis(fakeredis.aioredis.FakeRedis(decode_responses=True))
    mongo_module.set_client(AsyncMongoMockClient())

    engine = get_engine()
    async with engine.begin() as conn:
        await conn.run_sync(Base.metadata.drop_all)
        await conn.run_sync(Base.metadata.create_all)

    yield

    await redis_module.close_redis()


@pytest_asyncio.fixture
async def client():
    transport = ASGITransport(app=app)
    async with AsyncClient(transport=transport, base_url="http://test") as ac:
        yield ac


@pytest_asyncio.fixture
async def db():
    async with async_session_factory() as session:
        yield session


@pytest.fixture
def sample_genome_bytes() -> bytes:
    return genome_service.generate_random_genome(3)


@pytest_asyncio.fixture
async def test_user(client: AsyncClient) -> dict:
    resp = await client.post(
        "/auth/register",
        json={
            "username": "tester",
            "email": "tester@example.com",
            "password": "supersecret",
        },
    )
    assert resp.status_code == 201, resp.text
    return resp.json()


@pytest.fixture
def auth_headers(test_user: dict) -> dict:
    return {"Authorization": f"Bearer {test_user['access_token']}"}


@pytest_asyncio.fixture
async def second_user(client: AsyncClient) -> dict:
    resp = await client.post(
        "/auth/register",
        json={
            "username": "other",
            "email": "other@example.com",
            "password": "supersecret2",
        },
    )
    assert resp.status_code == 201, resp.text
    return resp.json()


@pytest.fixture
def second_headers(second_user: dict) -> dict:
    return {"Authorization": f"Bearer {second_user['access_token']}"}


@pytest_asyncio.fixture
async def admin_headers(client: AsyncClient, db) -> dict:
    """Register a user, promote to admin in the DB, and return a fresh token."""
    import uuid as _uuid

    from models.user import User

    resp = await client.post(
        "/auth/register",
        json={"username": "boss", "email": "boss@example.com", "password": "supersecret"},
    )
    assert resp.status_code == 201, resp.text
    user_id = _uuid.UUID(resp.json()["user"]["id"])
    user = await db.get(User, user_id)
    user.is_admin = True
    await db.commit()
    # Re-login so the access token carries the admin claim.
    login = await client.post(
        "/auth/login", json={"email": "boss@example.com", "password": "supersecret"}
    )
    return {"Authorization": f"Bearer {login.json()['access_token']}"}
