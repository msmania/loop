// Package server runs fields in real time and streams them to browsers.
package server

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"log"
	"math"
	"net/http"
	"os"
	"time"

	"github.com/coder/websocket"
	"github.com/coder/websocket/wsjson"

	"github.com/msmania/loop/genome"
	"github.com/msmania/loop/world"
)

const (
	beat      = 100 * time.Millisecond // how often the field is sent to browsers
	stepsBeat = 2                      // ticks per beat at speed 1
	maxSpeed  = 50
	maxSpawn  = 100 // entities in one spawn command
)

// Server owns a world. Only the goroutine in run touches config and the
// fields below it; everyone else sends a function to it.
type Server struct {
	name    string
	origins []string
	calls   chan func()
	ctx     context.Context // ends when the field stops
	stop    context.CancelFunc
	done    chan struct{} // closed when run has returned

	file  string        // where snapshots go
	every time.Duration // between snapshots; 0 for none

	config  world.Config
	world   *world.World
	seed    uint64
	paused  bool
	speed   int
	events  []world.Event // since the last beat
	clients map[chan any]bool
}

// start runs a field until its stop is called. It continues the snapshot in
// file if there is one.
func start(c world.Config, o Options, file string) *Server {
	s := &Server{
		name: c.Name, config: c, origins: o.Origins, calls: make(chan func()), done: make(chan struct{}),
		file: file, every: o.Snapshot, seed: o.Seed, speed: 1, clients: map[chan any]bool{},
	}
	s.ctx, s.stop = context.WithCancel(context.Background())
	if !s.restore() {
		s.reset()
	}
	go s.run()
	return s
}

// configure starts the field again with new settings, for everyone watching.
func (s *Server) configure(c world.Config) {
	s.call(s.ctx, func() {
		s.config = c
		s.reset()
		for out := range s.clients {
			// This must arrive, so make room by dropping old states.
			for len(out) > 0 {
				select {
				case <-out:
				default:
				}
			}
			send(out, s.hello())
		}
	})
}

func (s *Server) reset() {
	s.use(world.New(s.config, s.seed))
	s.world.Spawn(s.config.Population, nil)
}

func (s *Server) use(w *world.World) {
	s.world = w
	s.events = nil
	w.OnEvent = func(e world.Event) { s.events = append(s.events, e) }
}

// saved is a snapshot file.
type saved struct {
	world.Snapshot
	Seed   uint64 `json:"seed"`
	Speed  int    `json:"speed"`
	Paused bool   `json:"paused"`
}

func (s *Server) snapshot() saved { return saved{s.world.Snapshot(), s.seed, s.speed, s.paused} }

// save writes a snapshot. The field goes on without one if that fails.
func (s *Server) save() {
	data, err := json.Marshal(s.snapshot())
	if err == nil {
		err = world.WriteFile(s.file, data)
	}
	if err != nil {
		log.Printf("%s: no snapshot saved: %v", s.name, err)
	}
}

// restore continues the last snapshot. It reports false if that is not possible.
func (s *Server) restore() bool {
	if s.every == 0 {
		return false
	}
	data, err := os.ReadFile(s.file)
	if errors.Is(err, os.ErrNotExist) {
		return false
	}
	var old saved
	var w *world.World
	if err == nil {
		err = json.Unmarshal(data, &old)
	}
	if err == nil {
		w, err = world.Restore(s.config, old.Snapshot)
	}
	if err != nil {
		log.Printf("%s: starting from tick 0: %v", s.name, err)
		return false
	}
	s.use(w)
	s.seed, s.speed, s.paused = old.Seed, min(max(old.Speed, 1), maxSpeed), old.Paused
	return true
}

func (s *Server) run() {
	ticker := time.NewTicker(beat)
	defer ticker.Stop()
	defer close(s.done)
	var snapshots <-chan time.Time // never, if nil
	if s.every > 0 {
		t := time.NewTicker(s.every)
		defer t.Stop()
		snapshots = t.C
	}
	for {
		select {
		case <-s.ctx.Done():
			if s.every > 0 {
				s.save()
			}
			return
		case <-snapshots:
			s.save()
		case f := <-s.calls:
			f()
		case start := <-ticker.C:
			// Slow down rather than fall behind if the field is too busy.
			for i := 0; !s.paused && i < s.speed*stepsBeat && time.Since(start) < beat*3/4; i++ {
				s.world.Step()
			}
			s.broadcast()
		}
	}
}

// command is a message from a browser.
type command struct {
	Cmd    string `json:"cmd"` // pause, play, speed, spawn, reset, import or inspect
	Speed  int    `json:"speed"`
	Count  int    `json:"count"`
	Genome string `json:"genome"` // for spawn; random if empty
	ID     int    `json:"id"`     // for inspect

	Genomes []string `json:"genomes"` // for import
}

func (s *Server) serveSocket(rw http.ResponseWriter, r *http.Request) {
	conn, err := websocket.Accept(rw, r, &websocket.AcceptOptions{OriginPatterns: s.origins})
	if err != nil {
		return // Accept has written the error
	}
	defer conn.CloseNow()
	conn.SetReadLimit(world.MaxAlive * (2*genome.MaxLen + 8)) // enough to import world.MaxAlive genomes
	ctx, cancel := context.WithCancel(r.Context())
	defer cancel()
	defer context.AfterFunc(s.ctx, cancel)()

	out := make(chan any, 8)
	if !s.call(ctx, func() { out <- s.hello(); s.clients[out] = true }) {
		return
	}
	defer s.call(context.Background(), func() { delete(s.clients, out) })

	go func() {
		defer cancel()
		for {
			select {
			case <-ctx.Done():
				return
			case msg := <-out:
				wctx, done := context.WithTimeout(ctx, 5*time.Second)
				err := wsjson.Write(wctx, conn, msg)
				done()
				if err != nil {
					return
				}
			}
		}
	}()

	for {
		var c command
		if err := wsjson.Read(ctx, conn, &c); err != nil {
			return
		}
		if !s.call(ctx, func() { s.apply(c, out) }) {
			return
		}
	}
}

// call runs f in the goroutine that owns the world. It reports false if ctx
// ended or the field stopped first.
func (s *Server) call(ctx context.Context, f func()) bool {
	select {
	case s.calls <- f:
		return true
	case <-ctx.Done():
		return false
	case <-s.ctx.Done():
		return false
	}
}

func (s *Server) apply(c command, out chan any) {
	switch c.Cmd {
	case "pause":
		s.paused = true
	case "play":
		s.paused = false
	case "speed":
		s.speed = min(max(c.Speed, 1), maxSpeed)
	case "reset":
		s.seed++
		s.reset()
	case "spawn":
		var g *genome.Genome
		if c.Genome != "" {
			parsed, err := genome.Parse(c.Genome)
			if err != nil {
				send(out, map[string]any{"type": "error", "error": err.Error()})
				return
			}
			g = &parsed
		}
		s.world.Spawn(max(min(c.Count, maxSpawn, world.MaxAlive-len(s.world.Entities)), 0), g)
	case "import":
		if err := s.importSet(c.Genomes); err != nil {
			send(out, map[string]any{"type": "error", "error": err.Error()})
		}
	case "inspect":
		send(out, s.inspect(c.ID))
	}
}

// importSet starts the field again with one new entity for each genome instead
// of random ones.
func (s *Server) importSet(texts []string) error {
	if len(texts) == 0 || len(texts) > world.MaxAlive {
		return fmt.Errorf("a set must have 1 to %d entities, this one has %d", world.MaxAlive, len(texts))
	}
	genomes := make([]genome.Genome, len(texts))
	for i, text := range texts {
		var err error
		if genomes[i], err = genome.Parse(text); err != nil {
			return err
		}
	}
	s.seed++
	s.use(world.New(s.config, s.seed))
	for _, g := range genomes {
		s.world.Spawn(1, &g)
	}
	return nil
}

// serveExport sends a snapshot as a file to download.
func (s *Server) serveExport(rw http.ResponseWriter, r *http.Request) {
	result := make(chan saved, 1)
	if !s.call(r.Context(), func() { result <- s.snapshot() }) {
		http.NotFound(rw, r)
		return
	}
	snapshot := <-result
	rw.Header().Set("Content-Type", "application/json")
	rw.Header().Set("Content-Disposition", fmt.Sprintf(`attachment; filename="%s-%d.json"`, s.name, snapshot.Tick))
	json.NewEncoder(rw).Encode(snapshot)
}

// send drops the message if the browser is too slow to keep up.
func send(out chan any, msg any) {
	select {
	case out <- msg:
	default:
	}
}

func (s *Server) hello() any {
	return map[string]any{"type": "hello", "field": s.config, "traits": genome.Table}
}

func (s *Server) broadcast() {
	events := s.events
	s.events = nil
	if len(s.clients) == 0 {
		return
	}
	w := s.world
	generation := 0
	entities := make([][7]float64, len(w.Entities))
	for i, e := range w.Entities {
		generation = max(generation, e.Generation)
		entities[i] = [7]float64{float64(e.ID), round(e.X), round(e.Y), round(e.Traits[genome.Size]),
			round(e.Energy / w.Capacity(e)), round(e.Traits[genome.Aggression]), float64(e.Action)}
	}
	food := make([][2]float64, len(w.Food))
	for i, f := range w.Food {
		food[i] = [2]float64{round(f.X), round(f.Y)}
	}
	state := map[string]any{
		"type": "state", "tick": w.Tick, "paused": s.paused, "speed": s.speed, "seed": s.seed,
		"entities": entities, "food": food, "events": events,
		"births": w.Births, "deaths": w.Deaths, "generation": generation,
	}
	if len(w.Entities) > 0 {
		mean, typical := w.Mean()
		state["meanTraits"], state["typical"] = mean, typical.ID
	}
	// Encode once, not once per browser.
	msg, err := json.Marshal(state)
	if err != nil {
		panic(err) // only plain values above
	}
	for out := range s.clients {
		send(out, json.RawMessage(msg))
	}
}

func (s *Server) inspect(id int) any {
	e := s.world.Find(id)
	if e == nil {
		return map[string]any{"type": "entity", "id": id, "alive": false}
	}
	return map[string]any{
		"type": "entity", "id": id, "alive": true,
		"age": e.Age, "generation": e.Generation, "children": e.Children, "parents": e.Parents,
		"energy": round(e.Energy), "capacity": round(s.world.Capacity(e)),
		"action": e.Action, "genome": e.Genome.String(), "traits": e.Traits,
		"genes": [2][]foldedGene{foldGenes(e.Genome[0]), foldGenes(e.Genome[1])},
	}
}

func round(v float64) float64 { return math.Round(v*100) / 100 }

// foldedGene is a gene together with what its protein looks like.
type foldedGene struct {
	genome.Gene
	Fold genome.Fold `json:"fold"`
}

func foldGenes(s genome.Strand) []foldedGene {
	var genes []foldedGene
	for _, g := range s.Genes() {
		genes = append(genes, foldedGene{g, g.Protein.Fold()})
	}
	return genes
}
