from __future__ import annotations

import pytest
from httpx import AsyncClient

from services.auth_service import create_access_token


async def _register(client, username="alice", email="alice@example.com", password="password123"):
    return await client.post(
        "/auth/register",
        json={"username": username, "email": email, "password": password},
    )


@pytest.mark.asyncio
async def test_register_success(client: AsyncClient):
    resp = await _register(client)
    assert resp.status_code == 201
    body = resp.json()
    assert "access_token" in body
    assert body["user"]["username"] == "alice"
    # refresh token is set as an httpOnly cookie
    assert "set-cookie" in {k.lower() for k in resp.headers}


@pytest.mark.asyncio
async def test_register_duplicate_email(client: AsyncClient):
    await _register(client)
    resp = await _register(client, username="alice2", email="alice@example.com")
    assert resp.status_code == 409
    assert "email" in resp.json()["detail"].lower()


@pytest.mark.asyncio
async def test_register_duplicate_username(client: AsyncClient):
    await _register(client)
    resp = await _register(client, username="alice", email="other@example.com")
    assert resp.status_code == 409
    assert "username" in resp.json()["detail"].lower()


@pytest.mark.asyncio
async def test_register_weak_password(client: AsyncClient):
    resp = await _register(client, password="short")
    assert resp.status_code == 422


@pytest.mark.asyncio
async def test_register_bad_username(client: AsyncClient):
    resp = await _register(client, username="has space")
    assert resp.status_code == 422


@pytest.mark.asyncio
async def test_login_success(client: AsyncClient):
    await _register(client)
    resp = await client.post(
        "/auth/login", json={"email": "alice@example.com", "password": "password123"}
    )
    assert resp.status_code == 200
    assert "access_token" in resp.json()


@pytest.mark.asyncio
async def test_login_wrong_password(client: AsyncClient):
    await _register(client)
    resp = await client.post(
        "/auth/login", json={"email": "alice@example.com", "password": "wrongpass1"}
    )
    assert resp.status_code == 401


@pytest.mark.asyncio
async def test_login_unknown_email(client: AsyncClient):
    resp = await client.post(
        "/auth/login", json={"email": "nobody@example.com", "password": "password123"}
    )
    assert resp.status_code == 401


@pytest.mark.asyncio
async def test_me_with_token(client: AsyncClient, auth_headers: dict):
    resp = await client.get("/auth/me", headers=auth_headers)
    assert resp.status_code == 200
    assert resp.json()["username"] == "tester"


@pytest.mark.asyncio
async def test_me_without_token(client: AsyncClient):
    resp = await client.get("/auth/me")
    assert resp.status_code == 401


@pytest.mark.asyncio
async def test_me_expired_token(client: AsyncClient, monkeypatch):
    # Force tokens to expire immediately.
    from config import settings

    monkeypatch.setattr(settings, "jwt_access_expire_minutes", -1)
    token = create_access_token("00000000-0000-0000-0000-000000000000")
    resp = await client.get("/auth/me", headers={"Authorization": f"Bearer {token}"})
    assert resp.status_code == 401


@pytest.mark.asyncio
async def test_refresh_flow(client: AsyncClient):
    await _register(client)
    login = await client.post(
        "/auth/login", json={"email": "alice@example.com", "password": "password123"}
    )
    # cookie jar carries the refresh cookie
    resp = await client.post("/auth/refresh")
    assert resp.status_code == 200
    assert "access_token" in resp.json()
