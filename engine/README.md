# alife-engine

A real-time artificial-life simulation **server** in Go. It models diploid
genetics, trait expression, spatial interactions (combat, mating, predation), a
SEIRD disease system, lethal/deleterious gene load, and environmental events,
driven by YAML configuration. It runs a single shared world, consumes control and
spawn-pool commands over Redis, and streams world telemetry for the API/frontend.

## Build & run

```sh
go build ./...
REDIS_URL=redis://localhost:6379 go run ./cmd/engined   # run from the module root
go test ./...                                            # unit tests (no Redis needed)
```

Flags:

| flag       | default  | meaning                                            |
|------------|----------|----------------------------------------------------|
| `-config`  | `config` | dir with `traits.yaml`, `diseases.yaml`, `rules.yaml`, `world.yaml` |
| `-seed`    | `-1`     | override RNG seed from `rules.yaml` (-1 = keep file)|

`REDIS_URL` (env) selects the message bus. Real-time/streaming knobs live in
`config/world.yaml` (tick rate, snapshot Hz, keyframe cadence, sample threshold).

## Redis protocol (world-namespaced `engine:world:<id>:*`)

Engine → API channels: `snapshot` (throttled position frames: full keyframes +
deltas), `stats` (per tick), `events` (combat/mate/predation/infect/birth/death/
env), `status` (control acks + heartbeat). Keys: `current_tick`, `status:state`,
`snapshot:latest`. API → engine channel: `commands`
(`play|pause|set_speed|reset|add_spawn_pool|update_spawn_pool|remove_spawn_pool|
seed_now`). The Go structs in `wire/messages.go` are the single source of truth;
the Python API mirrors them. All simulation state lives behind one goroutine
(`runtime/loop.go`); commands and snapshots cross goroutines only via the bus.

## Genome

**Variable-length, tag-based diploid genome** (`GenomeA` + `GenomeB`). A strand is
a header plus a list of self-describing genes:

```
header: [0] version  [1] flags  [2..3] gene_count (uint16 BE)
gene  : [0..1] gene_id (uint16 BE; 0 = intron)  [2] flags  [3] payload_len  [..] payload
```

Genes are located by `gene_id` (mapped to traits in `traits.yaml`), not by
position, so they can be **duplicated, deleted, and reordered** — genome length
evolves over generations. A trait reads the payload of *every* gene carrying its
id; copies **aggregate within a strand** (copy-number variation: additive loci
sum, so more copies express more strongly up to the clamp), then the two alleles
combine by per-trait dominance (`additive`/`dominant`/`recessive`/`codominant`).
Gene flags: bit 7 = activation (an intron may adopt a coding id via mutation —
gene birth), bit 6 = crossover suppressor (lowers recombination at that gene).
Mutation is point (payload bit flips) **plus structural** (gene duplication,
deletion, insertion, activation). `genome.ExtractBits` decodes bit fields from a
payload.

## Packages

- `genome` — gene format, bit extraction, trait registry, diploid expression with
  copy-number aggregation, gene-walk crossover, point + structural mutation.
- `entity` — `Entity` (diploid + runtime state) and `Population` management.
- `spatial` — uniform-grid spatial hash with radius neighbor queries.
- `disease` — `Pathogen` definitions, SEIRD `Infection` state machine, distance-
  and resistance-weighted transmission.
- `lethal` — lethal/deleterious genotype evaluation (dominant/recessive lethals,
  graded fitness penalties).
- `events` — environmental triggers (famine, bloom, plague, bottleneck).
- `simulation` — the tick (`Step` returns telemetry + an event `Frame`),
  interaction systems (`combat.go`, `mating.go`, `predation.go`, `energy.go`),
  and control/snapshot API (`control.go`).
- `spawn` — user-owned spawn pools/zones that seed founders over time.
- `wire` — the Redis JSON message + genome-encoding contract (shared with the API).
- `runtime` — the long-running server: tick loop, command intake, throttled
  publisher, and the `Bus` abstraction (Redis in prod, in-memory in tests).

## Tick order

1. Environmental events → 1b. spawn-pool seeding → 2. rebuild spatial grid →
3. movement → 4. interactions (predation/combat/mating) → 5. disease transmission
+ SEIRD progression → 6. metabolism/food/aging/death → 7. integrate newborns,
compact the dead, emit telemetry + the event frame.

## Configuration

All tunables live in `config/*.yaml`: trait descriptors and dominance
(`traits.yaml`), pathogen epidemiology (`diseases.yaml`), and world/energy/
combat/mating/predation/disease/crossover/mutation/event parameters
(`rules.yaml`).
