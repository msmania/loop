# Loop

Artificial life in a 2D field. Entities move, eat, mate and fight; their genome
decides how. The question behind it: is a gene that is strong in one field also
strong in others?

Named after the novel [ループ](https://ja.wikipedia.org/wiki/ループ_(鈴木光司の小説)) by Koji Suzuki.

## Run

Needs Go 1.26 or later.

```sh
make serve            # on port 8080
make serve PORT=8081
```

Open <http://localhost:8080>. Each field has a tab. To show fields from other
servers too, list them all: `?fields=localhost:8080/meadow,localhost:8081/desert`.

**Fields** are added, changed and deleted on the page. A new field starts with
the settings of the one you are looking at. Saving a change restarts that field.
They are kept as one file each in `data/`, which `loop run` can read too. When
`data/` has no fields, the server starts with a copy of `fields/`.

**Snapshots** of each world are saved next to its field every minute and when
the server stops, so a restart continues where it was. `LOOP_SNAPSHOT` sets
another interval, such as `30s` or `10m`; with `0`, every start is from tick 0.
A world whose settings changed starts again.

**Export** downloads everything alive in a field. **Import** starts a field
again with new entities that have the genomes in such a file, to see how a set
that evolved in one field does in another. Ages, energy and generations start
over.

On an address other computers can reach, fields can only be edited if the
environment variable `LOOP_PASSWORD` is set, and only with that password. Behind
a proxy, set it even if the server itself listens on localhost. The other
controls, such as pause, reset, spawn and import, never need a password.

```sh
make build

# Without a browser: 10 seeds in each field, then a summary.
./build/loop run fields/*.yaml

# Do copies of one genome survive everywhere? No mutation in this mode.
./build/loop run -typical fields/meadow.yaml         # prints a genome that evolved
./build/loop run -genome genome.txt fields/*.yaml    # a file, or the letters
```

## How it works

**Genome** (`genome/`). Two strands of the letters A, C, G and T, one from each
parent. No position stands for a trait. Genes are found by their start and stop
signals, introns are cut out of them, and what is left is translated into a chain
of amino acids by the real genetic code. The chain folds on a grid, and the amino
acids around its largest pocket push traits up or down. So good genes are rare and
easily broken, a gene affects several traits, and a trait depends on several genes.
There are no sexes. A child gets one recombined strand from each parent, with a
few mutations. [From genome to traits](docs/genome.md) has the details.

- Body, paid for in energy: size, speed, vision
- Efficiency, better in any field but rare: digestion, metabolism
- Behaviour: food pull, mate pull, aggression, fear, mate energy

**One tick of an entity** (`world/step.go`)

1. Decide. Everything in sight gives an urge: a trait times how close the thing
   is. Hunger also scales food and hunting. The strongest urge wins; with none,
   it wanders.
2. Move, then eat, mate or fight if the target is in reach.
3. Pay energy for living and moving. At zero it starves; at the age limit it dies.

A child's energy comes out of its parents, so food is the only source.

[How an entity behaves](docs/behavior.md) has the formulas and an example.

**Field** (`world/config.go`). A field file needs only the values that differ
from `Default`; `Settings` has the limits. The same field and seed always give the same history.

**Server** (`server/`). Fields on one server share an address and nothing else:
each has its own world, clock and goroutine.

**Code**

- `genome/`: inheritance, translation into proteins, folding, and traits
- `world/`: the simulation; knows nothing about servers
- `server/`: runs worlds in real time and streams them over WebSockets
- `web/`: the page, plain JavaScript with no build step
- `run.go`, `serve.go`: the two commands

`make test` runs the checks.

## Deploy

Every push to `main` publishes `ghcr.io/msmania/loop` for amd64 and arm64,
tagged `latest` and `sha-<commit>`. The container serves its fields on port
8080 over plain HTTP. To build and run it here:

```sh
docker build -f deploy/Dockerfile -t loop .
docker run --rm -p 8080:8080 -v loop-data:/data -e LOOP_PASSWORD=... loop
```

Fields are kept in `/data`, or in another directory if you set `LOOP_DIR`.
Without a volume there, edits and worlds are lost when the container is replaced. The
container runs as `nobody`, which must be able to write to the volume.

Run a single instance: two would show different worlds and overwrite each
other's files.

## License

[MIT](LICENSE)
