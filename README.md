# ALife — a gamified artificial-life platform

A shared, real-time artificial-life world you can play with: design genomes, drop
them into spawn zones, and watch populations interact, evolve, and compete. The
simulation runs continuously on a Go engine; an async FastAPI server bridges it to
clients and streams the live world over WebSockets; a React 19 frontend (planned)
renders it and provides the gene-editor and controls.

```
┌─────────────┐   REST + WebSocket   ┌─────────────┐   Redis pub/sub    ┌──────────────┐
│  React 19   │ ───────────────────▶ │   FastAPI    │ ─────────────────▶ │  Go engine   │
│  frontend   │ ◀─────────────────── │   API server │ ◀───────────────── │ (engined)    │
└─────────────┘   snapshots/stats    └─────────────┘  commands/telemetry └──────────────┘
                                       │  │  │
                              Postgres ┘  │  └ MongoDB (tick stats / event history)
                              (users, genomes,│
                               spawn pools,    Redis (live state, pub/sub, rate limits)
                               lineage, leaderboard)
```

- **`engine/`** — the headless Go simulation **server**. Single shared world,
  real-time tick loop, command-driven (play/pause/speed/spawn), publishes world
  telemetry over Redis. See [engine/README.md](engine/README.md).
- **`api/`** — async FastAPI server: auth, genome/spawn-pool CRUD, world control,
  lineage/leaderboard, and the WebSocket stream. Bridges the engine to clients.
  See [api/README.md](api/README.md).
- **`testdata/`** — `golden_genome.json`, the cross-language genome contract
  fixture (decoded identically by the Go engine and the Python API).

## How it works

1. A user designs a **genome** and assigns it to a **spawn pool** — a zone with a
   spawn rate and population cap. The API persists it and relays an
   `add_spawn_pool` command to the engine.
2. The engine seeds founder entities from each pool, runs the world in real time,
   and publishes **snapshots** (positions), **stats** (per-tick telemetry), and
   **events** (combat / mating / predation / infection / birth / death).
3. The API fans telemetry out to WebSocket clients (with per-client viewport
   filtering), projects births/deaths into the **lineage** closure table, and
   periodically snapshots the **leaderboard**.
4. Admins control the shared world (play / pause / speed / reset); everyone else
   views, streams, and manages their own pools.

### Genome model (shared contract)

A **variable-length, tag-based diploid genome**: each strand is a header plus a
list of self-describing genes (`gene_id | flags | payload_len | payload`). Genes
are located by id, so mutation can **duplicate and delete** them — genome length
evolves and gene copy-number matters (additive loci sum across copies). The Go
engine and the Python API implement the identical format, pinned by the golden
vector in `testdata/`. Details in [engine/README.md](engine/README.md#genome).

## Quickstart (full stack)

Requires Docker. From this directory:

```sh
cp .env.example .env        # set POSTGRES_PASSWORD and JWT_SECRET
docker compose up --build   # postgres, mongo, redis, engine, api
docker compose exec api alembic upgrade head   # apply DB migrations
```

The API is then on `http://localhost:8000` (OpenAPI docs at `/docs`,
`GET /health` reports engine connectivity). A first admin is promoted by setting
`users.is_admin = true` for your account (see api/README.md).

## Local development

Run each component on its own — see the per-component READMEs:

- Engine: [engine/README.md](engine/README.md) — `go test ./...` (no infra),
  `REDIS_URL=… go run ./cmd/engined`.
- API: [api/README.md](api/README.md) — `pytest` (fully offline), `uvicorn main:app --reload`.

## Tests

```sh
cd engine && go test ./...     # genome, genetics, runtime, spawn, wire
cd api && pytest               # auth, genome, spawn pools, world, bridge, ws, lineage
```

Both suites run without external services (the engine uses an in-memory message
bus; the API uses SQLite + fakeredis + mongomock). The cross-language golden test
runs on both sides and fails if the engine and API ever disagree on the genome
format — the integration contract's tripwire.

## Configuration

- **`.env`** (compose) — `POSTGRES_PASSWORD`, `JWT_SECRET`, `ENV`, `CORS_ORIGINS`.
  In `ENV=production` the API refuses to boot with a default secret or wildcard CORS.
- **`engine/config/*.yaml`** — simulation tunables: `traits.yaml` (loci, dominance,
  gene ids), `diseases.yaml` (pathogens), `rules.yaml` (world, energy, combat,
  mating, predation, crossover/mutation), `world.yaml` (tick rate, snapshot cadence).
  This directory is mounted into both the engine and the API.

## Status

The engine ↔ API loop is implemented and tested end-to-end against an in-memory
bus and offline fixtures. Running the real Redis-backed stack
(`docker compose up`) needs a Docker-capable environment; the React frontend is
the next piece, building against the REST + WebSocket contract documented in
[api/README.md](api/README.md#frontend-contract).
