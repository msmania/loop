// Package server runs fields in real time and streams them to browsers.
package server

import (
	"context"
	"encoding/json"
	"math"
	"net/http"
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

	config  world.Config
	world   *world.World
	seed    uint64
	paused  bool
	speed   int
	events  []world.Event // since the last beat
	clients map[chan any]bool
}

// start runs a field until its stop is called. Pages from origins, given as
// host patterns, may connect to it in addition to its own page.
func start(c world.Config, seed uint64, origins []string) *Server {
	s := &Server{name: c.Name, config: c, origins: origins, calls: make(chan func()), seed: seed, speed: 1, clients: map[chan any]bool{}}
	s.ctx, s.stop = context.WithCancel(context.Background())
	s.reset()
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
	s.world = world.New(s.config, s.seed)
	s.world.OnEvent = func(e world.Event) { s.events = append(s.events, e) }
	s.events = nil
	s.world.Spawn(s.config.Population, nil)
}

func (s *Server) run() {
	ticker := time.NewTicker(beat)
	defer ticker.Stop()
	for {
		select {
		case <-s.ctx.Done():
			return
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
	Cmd    string `json:"cmd"` // pause, play, speed, spawn, reset or inspect
	Speed  int    `json:"speed"`
	Count  int    `json:"count"`
	Genome string `json:"genome"` // for spawn; random if empty
	ID     int    `json:"id"`     // for inspect
}

func (s *Server) serveSocket(rw http.ResponseWriter, r *http.Request) {
	conn, err := websocket.Accept(rw, r, &websocket.AcceptOptions{OriginPatterns: s.origins})
	if err != nil {
		return // Accept has written the error
	}
	defer conn.CloseNow()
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
	case "inspect":
		send(out, s.inspect(c.ID))
	}
}

// send drops the message if the browser is too slow to keep up.
func send(out chan any, msg any) {
	select {
	case out <- msg:
	default:
	}
}

func (s *Server) hello() any {
	return map[string]any{"type": "hello", "field": s.config, "genes": genome.Genes}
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
	mean := w.MeanGenome()
	// Encode once, not once per browser.
	msg, err := json.Marshal(map[string]any{
		"type": "state", "tick": w.Tick, "paused": s.paused, "speed": s.speed, "seed": s.seed,
		"entities": entities, "food": food, "events": events,
		"births": w.Births, "deaths": w.Deaths, "generation": generation,
		"meanGenome": mean.String(), "meanTraits": mean.Traits(),
	})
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
	}
}

func round(v float64) float64 { return math.Round(v*100) / 100 }
