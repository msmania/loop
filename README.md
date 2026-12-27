# Loop

Artificial life in a 2D field. Entities move, eat, mate and fight; their genome
decides how. The question behind it: is a gene that is strong in one field also
strong in others?

Named after the novel [ループ](https://ja.wikipedia.org/wiki/ループ_(鈴木光司の小説)) by Koji Suzuki.

## Run

Needs Go 1.26 or later.

```sh
make serve                         # every field, on port 8080
make serve FIELD=desert PORT=8081  # only one
```

Open <http://localhost:8080>. Each field has a tab. To show fields from other
servers too, list them all: `?fields=localhost:8080/meadow,localhost:8081/desert`.
There is no login: anyone who can reach a server can control it.

```sh
make build

# Without a browser: 10 seeds in each field, then a summary.
./build/loop run fields/*.yaml

# Do copies of one genome survive everywhere? No mutation in this mode.
./build/loop run -genome dcf7bf91796d7f5c fields/*.yaml
```

## How it works

**Genome** (`genome/`). Two strands, one from each parent, with one byte per
gene. A trait is the average of the two. There are no sexes. A child gets one
recombined strand from each parent, with a few small mutations.

- Body, paid for in energy: size, speed, vision
- Behaviour: food pull, mate pull, aggression, fear, mate energy

**One tick of an entity** (`world/step.go`)

1. Decide. Everything in sight gives an urge: a gene times how close the thing
   is. Hunger also scales food and hunting. The strongest urge wins; with none,
   it wanders.
2. Move, then eat, mate or fight if the target is in reach.
3. Pay energy for living and moving. At zero it starves; at the age limit it dies.

A child's energy comes out of its parents, so food is the only source.

**Field** (`fields/*.yaml`). Only the values that differ from `Default` in
`world/config.go`. The same field and seed always give the same history.

**Server** (`server/`). Fields on one server share an address and nothing else:
each has its own world, clock and goroutine.

**Code**

- `genome/`: genes, inheritance, hex format
- `world/`: the simulation; knows nothing about servers
- `server/`: runs worlds in real time and streams them over WebSockets
- `web/`: the page, plain JavaScript with no build step
- `run.go`, `serve.go`: the two commands

`make test` runs the checks.

## Deploy

Every push to `main` publishes `ghcr.io/msmania/loop` for amd64 and arm64,
tagged `latest` and `sha-<commit>`. The container serves every field on port
8080 over plain HTTP. To build and run it here:

```sh
docker build -f deploy/Dockerfile -t loop .
docker run --rm -p 8080:8080 loop
```

Run a single instance: worlds live in memory, so a second instance would show
different ones, and a restart begins again.

## License

[MIT](LICENSE)
