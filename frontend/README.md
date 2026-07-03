# ALife Frontend

React + TypeScript + Vite + Tailwind CSS v4 client for the ALife platform. Talks
to the FastAPI backend (`../api`) over HTTP + a live WebSocket world feed.

## Features

- **Auth** — register / login / logout with JWT access tokens and transparent
  refresh-on-401 (httpOnly refresh cookie).
- **World** — real-time canvas of every living entity from the `/ws` snapshot
  stream (colored by diet, sized by trait, infection rings), live population
  stats, an event ticker, click-to-inspect, and admin play/pause/speed/reset
  controls.
- **Genome Lab** — randomize genomes, recombine two parents via crossover,
  preview decoded traits against `traits.yaml`, save named genomes.
- **Spawn Pools** — create/pause/seed/delete zones that continuously spawn a
  genome into the world.
- **My Entities** — table of your lineage with descendant counts.
- **Entity detail** — traits, lineage stats, and a descendant tree.
- **Leaderboard** — most descendants / longest lived / deepest lineage.

## Develop

```sh
npm install
npm run dev        # http://localhost:5173
```

The dev server proxies API routes and `/ws` to `http://localhost:8000` (the
FastAPI app). Override with `VITE_API_TARGET`:

```sh
VITE_API_TARGET=http://localhost:8000 npm run dev
```

Run the backend separately (`cd ../api && uvicorn main:app --reload`).

## Build

```sh
npm run build      # tsc typecheck + vite production build → dist/
npm run preview    # serve the built bundle
```

## Docker

`Dockerfile` builds the static bundle and serves it via nginx, reverse-proxying
API + WebSocket traffic to the `api` service. To wire it into the root
`docker-compose.yml`, add:

```yaml
  frontend:
    build: ./frontend
    depends_on:
      api:
        condition: service_started
    ports:
      - "8080:80"
```

## Structure

```
src/
  lib/         api client, WebSocket manager, types, React Query hooks
  auth/        AuthContext (token storage, bootstrap, login/register)
  components/  ui primitives, Layout, TraitList, world/ (canvas, socket hook, admin)
  pages/       Login, World, GenomeLab, SpawnPools, Entities, EntityDetail, Leaderboard
```

World bounds are 0–80 on both axes (matches the engine's `world_width/height`).
