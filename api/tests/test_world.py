from __future__ import annotations

import base64

import pytest

from services.genome_service import generate_random_genome


@pytest.mark.asyncio
async def test_world_status_open_to_users(client, auth_headers):
    resp = await client.get("/world/status", headers=auth_headers)
    assert resp.status_code == 200
    body = resp.json()
    # Engine isn't running in tests, so it reports disconnected.
    assert body["engine_connected"] is False


@pytest.mark.asyncio
async def test_world_control_requires_admin(client, auth_headers):
    resp = await client.post("/world/pause", headers=auth_headers)
    assert resp.status_code == 403


@pytest.mark.asyncio
async def test_admin_can_pause(client, admin_headers):
    resp = await client.post("/world/pause", headers=admin_headers)
    assert resp.status_code == 200
    # No engine connected, so the command is sent but not acknowledged.
    assert resp.json()["ok"] is True


@pytest.mark.asyncio
async def test_world_control_unauthenticated(client):
    assert (await client.post("/world/play")).status_code in (401, 403)


@pytest.mark.asyncio
async def test_genome_idor(client, auth_headers, second_headers):
    """User B cannot read or delete user A's genome."""
    raw = base64.b64encode(generate_random_genome()).decode()
    created = await client.post(
        "/genomes", headers=auth_headers, json={"name": "secret", "raw_bytes": raw}
    )
    genome_id = created.json()["id"]

    assert (await client.get(f"/genomes/{genome_id}", headers=second_headers)).status_code == 404
    assert (
        await client.delete(f"/genomes/{genome_id}", headers=second_headers)
    ).status_code == 404
    # Owner still can.
    assert (await client.get(f"/genomes/{genome_id}", headers=auth_headers)).status_code == 200
