# ALife API

Async FastAPI server for the ALife artificial-life platform. Engine-only backend
(no frontend): it persists users/genomes/entities/lineage, bridges the Go
simulation engine over Redis pub/sub, and streams the live world over WebSockets.

## Stack

FastAPI · SQLAlchemy 2.0 async + asyncpg (PostgreSQL) · motor (MongoDB) ·
redis-py async · Pydantic v2 · python-jose (JWT) · bcrypt · Alembic ·
pytest + pytest-asyncio.

## Layout

| Path | Responsibility |
|------|----------------|
| `config.py` | env-driven settings |
| `db/` | async Postgres engine/session, motor client, redis client |
| `models/` | SQLAlchemy ORM models |
| `schemas/` | Pydantic v2 request/response schemas (base64 handled here) |
| `services/auth_service.py` | bcrypt + JWT |
| `services/genome_service.py` | binary genome parse/encode/decode/validate/breed |
| `services/lineage_service.py` | closure-table writes + tree/stat reads |
| `services/engine_bridge.py` | Redis pub/sub bridge to the Go engine |
| `services/leaderboard_updater.py` | periodic leaderboard snapshots |
| `routes/` | auth, genomes, genome tools, entities, lineage, leaderboard, ws |
| `middleware/` | JWT bearer deps, per-IP Redis rate limiter |
| `alembic/` | migrations |
| `tests/` | pytest suite (SQLite + fakeredis + mongomock) |

## Run the whole stack

From the repository root (one level up):

```sh
cp .env.example .env      # set POSTGRES_PASSWORD and JWT_SECRET
docker compose up --build
```

API on `http://localhost:8000` (OpenAPI docs at `/docs`).

Apply migrations against the running Postgres:

```sh
docker compose exec api alembic upgrade head
```

## Local development

```sh
cd api
python3.12 -m venv .venv && . .venv/bin/activate
pip install -r requirements.txt
uvicorn main:app --reload
```

## Tests

```sh
cd api && . .venv/bin/activate
pytest
```

The suite runs fully offline: SQLite (`aiosqlite`) for Postgres, `fakeredis` for
Redis, and `mongomock-motor` for MongoDB. Background tasks are disabled in tests
via `ENABLE_BACKGROUND_TASKS=false`.

## Genome binary format

**Variable-length, tag-based strand**, identical to the Go engine
(`engine/genome/genome.go`): a 4-byte header (`version, flags, gene_count`) plus a
list of genes, each `gene_id (uint16 BE) | flags | payload_len | payload`. Genes
are located by `gene_id` (not position), so they can be duplicated/deleted —
genome length evolves over generations (copy-number variation).

Users design one strand; founders are **homozygous** (it duplicates into both
alleles). A trait reads the payload of every gene carrying its id; copies
aggregate within a strand (additive loci sum across copies), then the two alleles
combine by dominance — `additive` traits **sum then clamp**. The contract is
pinned by a cross-language golden vector (`testdata/golden_genome.json`, checked by
`tests/test_golden.py` and `engine/genome/golden_test.go`).

## Frontend contract

### REST
`auth` (register/login/refresh/logout/me) · `genomes` CRUD · `genome` tools
(`/decode`, `/random`, `/crossover`, `/traits-config`) · `spawn-pools` CRUD +
`/{id}/seed` · `world` (`/play` `/pause` `/speed` `/reset` — admin; `/status`
`/stats` `/stats/history`) · `leaderboard` · `entities`/`lineage` reads.

### WebSocket `/ws?token=<access_jwt>`
Server → client: `hello`, then `snapshot` (full keyframe + deltas, viewport
filtered), `stats`, `events`, `status`. Client → server: `set_viewport`,
`follow`/`unfollow`, `ping`. Full shapes in `schemas/ws.py`, mirroring
`engine/wire/messages.go`.

## Engine integration (Redis)

The Go engine (`engined`) runs a real-time loop and speaks a world-namespaced
protocol (`engine:world:<id>:{snapshot,stats,events,status,commands}` channels
plus `current_tick`/`status:state`/`snapshot:latest` keys). The API's
`engine_bridge` consumes telemetry → fans out to WS + projects births/deaths into
Postgres; `world_service` relays control/spawn commands. `/health` reports
`engine_connected` from the engine's status heartbeat.

## Notes

- **Single worker only:** the engine bridge runs as in-process asyncio tasks, so
  the API must run with one worker (the Dockerfile enforces this).
- Genome validation always runs before any DB write or command publish; entity
  IDs come from the engine (births), pool/genome IDs are server-generated.
- **Production:** set `ENV=production` (refuses insecure `JWT_SECRET`/wildcard
  CORS), an explicit `CORS_ORIGINS` allowlist, and keep `COOKIE_SECURE=true`.
