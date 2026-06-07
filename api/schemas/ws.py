"""Canonical WebSocket message contract for the React frontend.

These models document the shapes exchanged over ``/ws?token=<jwt>``. The server
sends dicts built from engine telemetry (mirroring engine/wire/messages.go); the
client sends the control messages below. Keep field names in sync with the Go
``wire`` package — they are the same protocol.

Server -> client message ``type`` values:
  - ``hello``    : handshake; world status + identity
  - ``snapshot`` : position frame (full keyframe or delta); see EntitySnap
  - ``stats``    : per-tick population telemetry
  - ``events``   : per-tick interaction/lifecycle events
  - ``status``   : world control state / command acks (admins + broadcasts)
  - ``error``    : ``{code, message}``

Client -> server message ``type`` values:
  - ``set_viewport`` : {min_x,min_y,max_x,max_y} — server filters snapshots to it
  - ``follow``       : {entity_id} — always include this entity regardless of viewport
  - ``unfollow``     : {}
  - ``ping``         : {} -> server replies ``pong``
"""

from __future__ import annotations

from pydantic import BaseModel, Field


class Hello(BaseModel):
    type: str = "hello"
    world: str = "main"
    tick: int = 0
    tick_rate: float = 0.0
    running: bool = False
    user_id: str | None = None
    is_admin: bool = False


class SetViewport(BaseModel):
    type: str = "set_viewport"
    min_x: float
    min_y: float
    max_x: float
    max_y: float


class Follow(BaseModel):
    type: str = "follow"
    entity_id: str


class WSError(BaseModel):
    type: str = "error"
    code: str = "bad_request"
    message: str = Field(default="")
