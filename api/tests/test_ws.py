from __future__ import annotations

import pytest
from fastapi.testclient import TestClient

from main import app
from routes.ws import ConnectionManager
from services.auth_service import create_access_token


class FakeWS:
    """Minimal stand-in for a Starlette WebSocket used by ConnectionManager."""

    def __init__(self, fail: bool = False) -> None:
        self.sent: list[dict] = []
        self.fail = fail
        self.accepted = False

    async def accept(self) -> None:
        self.accepted = True

    async def send_json(self, message: dict) -> None:
        if self.fail:
            raise RuntimeError("dead connection")
        self.sent.append(message)


# ---- ConnectionManager unit tests ----------------------------------------- #
@pytest.mark.asyncio
async def test_broadcast_reaches_all():
    mgr = ConnectionManager()
    a, b = FakeWS(), FakeWS()
    await mgr.connect(a, "u1", False)
    await mgr.connect(b, "u2", False)
    assert a.accepted and b.accepted

    await mgr.broadcast({"type": "stats", "tick": 1})
    assert {"type": "stats", "tick": 1} in a.sent
    assert {"type": "stats", "tick": 1} in b.sent


@pytest.mark.asyncio
async def test_broadcast_removes_dead_client():
    mgr = ConnectionManager()
    good, bad = FakeWS(), FakeWS(fail=True)
    await mgr.connect(good, None, False)
    await mgr.connect(bad, None, False)
    assert mgr.count == 2

    await mgr.broadcast({"type": "ping"})
    assert mgr.count == 1
    assert len(good.sent) == 1


@pytest.mark.asyncio
async def test_disconnect_removes_client():
    mgr = ConnectionManager()
    a = FakeWS()
    await mgr.connect(a, None, False)
    assert mgr.count == 1
    await mgr.disconnect(a)
    assert mgr.count == 0


@pytest.mark.asyncio
async def test_snapshot_viewport_filtering():
    mgr = ConnectionManager()
    ws = FakeWS()
    client = await mgr.connect(ws, "u1", False)
    client.viewport = (0.0, 0.0, 10.0, 10.0)

    snapshot = {
        "type": "snapshot",
        "tick": 1,
        "full": True,
        "entities": [
            {"id": "in", "x": 5.0, "y": 5.0},
            {"id": "out", "x": 50.0, "y": 50.0},
        ],
    }
    await mgr.broadcast_snapshot(snapshot)
    sent = ws.sent[-1]
    ids = [e["id"] for e in sent["entities"]]
    assert ids == ["in"]


@pytest.mark.asyncio
async def test_snapshot_follow_overrides_viewport():
    mgr = ConnectionManager()
    ws = FakeWS()
    client = await mgr.connect(ws, "u1", False)
    client.viewport = (0.0, 0.0, 10.0, 10.0)
    client.followed = "out"

    snapshot = {
        "type": "snapshot",
        "entities": [{"id": "out", "x": 99.0, "y": 99.0}],
    }
    await mgr.broadcast_snapshot(snapshot)
    assert [e["id"] for e in ws.sent[-1]["entities"]] == ["out"]


# ---- endpoint connect tests (TestClient) ---------------------------------- #
def test_connect_sends_hello_then_acks():
    token = create_access_token("00000000-0000-0000-0000-000000000001")
    with TestClient(app) as c:
        with c.websocket_connect(f"/ws?token={token}") as ws:
            hello = ws.receive_json()
            assert hello["type"] == "hello"
            assert hello["user_id"] == "00000000-0000-0000-0000-000000000001"

            ws.send_json({"type": "follow", "entity_id": "e1"})
            ack = ws.receive_json()
            assert ack["type"] == "ack"
            assert ack["following"] == "e1"


def test_ping_pong():
    with TestClient(app) as c:
        with c.websocket_connect("/ws") as ws:
            assert ws.receive_json()["type"] == "hello"
            ws.send_json({"type": "ping"})
            assert ws.receive_json()["type"] == "pong"


def test_set_viewport_ack():
    with TestClient(app) as c:
        with c.websocket_connect("/ws") as ws:
            assert ws.receive_json()["type"] == "hello"
            ws.send_json(
                {"type": "set_viewport", "min_x": 0, "min_y": 0, "max_x": 10, "max_y": 10}
            )
            ack = ws.receive_json()
            assert ack["type"] == "ack"
            assert ack["viewport"] == [0, 0, 10, 10]
