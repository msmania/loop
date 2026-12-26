# Loop

Artificial life in a 2D field. Entities move, eat, mate and fight; their genome
decides how. The question behind it: is a gene that is strong in one field also
strong in others?

Named after the novel [ループ](https://ja.wikipedia.org/wiki/ループ_(鈴木光司の小説)) by Koji Suzuki.

## Run

Needs Go 1.26 or later.

```sh
# One server is one field. Start as many as you like, each in its own terminal.
make serve FIELD=meadow PORT=8080
make serve FIELD=desert PORT=8081
```

Open <http://localhost:8080/?fields=localhost:8080,localhost:8081> to get a
tab for each, or add fields on the page.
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

**Code**

- `genome/`: genes, inheritance, hex format
- `world/`: the simulation; knows nothing about servers
- `server/`: runs a world in real time and streams it over a WebSocket
- `web/`: the page, plain JavaScript with no build step
- `run.go`, `serve.go`: the two commands

`make test` runs the checks.

## License

[MIT](LICENSE)
