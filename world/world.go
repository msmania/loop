// Package world simulates one field. A World is not safe for concurrent use:
// one goroutine must own it.
package world

import (
	"math"
	"math/rand/v2"

	"github.com/msmania/loop/genome"
)

// MaxAlive stops births in a field that grows without end, which its settings
// can cause. Fields with a balance stay far below it.
const MaxAlive = 2000

// Action is what an entity decided to do in the last tick.
type Action int

const (
	Wander Action = iota
	Eat
	Mate
	Hunt
	Flee
)

// Causes of death.
const (
	Starved = "starved"
	Killed  = "killed"
	OldAge  = "old age"
)

// Entity is one living thing.
type Entity struct {
	ID         int
	Parents    [2]int // 0 if it was spawned
	Generation int
	Genome     genome.Genome
	Traits     genome.Traits // expressed from Genome once, at birth

	X, Y     float64
	Heading  float64 // where it wanders, in radians
	Energy   float64
	Age      int
	Children int
	Action   Action

	cooldown int
	dead     bool
}

// Food is one item on the ground.
type Food struct {
	X, Y  float64
	eaten bool
}

// Event is something that happened to an entity.
type Event struct {
	Tick  int    `json:"tick"`
	Kind  string `json:"kind"` // spawn, birth, fight or death
	ID    int    `json:"id"`
	Other int    `json:"other,omitempty"` // birth: a parent; fight: the loser; death: the killer
	// Death only.
	Cause    string `json:"cause,omitempty"`
	Age      int    `json:"age,omitempty"`
	Children int    `json:"children,omitempty"`
}

// World is a field and everything in it.
type World struct {
	Config   Config
	Tick     int
	Entities []*Entity
	Food     []Food
	Births   int
	Deaths   map[string]int // by cause

	OnEvent  func(Event) // may be nil
	NoMutate bool        // children only recombine their parents' genes

	rng        *rand.Rand
	source     *rand.PCG // of rng
	nextID     int
	foodDue    float64 // carries the fraction of an item to the next tick
	newborn    []*Entity
	entityGrid *grid
	foodGrid   *grid
}

// New creates a field with food but no entities. The same config and seed
// always give the same history.
func New(c Config, seed uint64) *World {
	w := empty(c, rand.NewPCG(seed, 0))
	for len(w.Food) < c.Food.Max/2 {
		w.growFood()
	}
	return w
}

func empty(c Config, source *rand.PCG) *World {
	return &World{
		Config:     c,
		Deaths:     map[string]int{},
		rng:        rand.New(source),
		source:     source,
		entityGrid: newGrid(c.Width, c.Height),
		foodGrid:   newGrid(c.Width, c.Height),
	}
}

// Spawn adds n entities at random positions in the spawn zone. They have
// random genomes if g is nil.
func (w *World) Spawn(n int, g *genome.Genome) {
	for range n {
		e := &Entity{}
		if g != nil {
			e.Genome = *g
		} else {
			e.Genome = genome.Random(w.rng)
		}
		e.X, e.Y = w.pointIn(w.Config.SpawnZone)
		w.enter(e)
		e.Energy = w.Capacity(e) / 2
		w.Entities = append(w.Entities, e)
		w.emit(Event{Kind: "spawn", ID: e.ID})
	}
}

// Find returns the living entity with this ID, or nil.
func (w *World) Find(id int) *Entity {
	for _, e := range w.Entities {
		if e.ID == id {
			return e
		}
	}
	return nil
}

// Capacity is the most energy an entity can hold.
func (w *World) Capacity(e *Entity) float64 {
	return w.Config.Life.Capacity * e.Traits[genome.Size]
}

// Mean is the average of the traits of the living, and the entity most like
// it. There must be at least one.
func (w *World) Mean() (genome.Traits, *Entity) {
	ts := make([]genome.Traits, len(w.Entities))
	for i, e := range w.Entities {
		ts[i] = e.Traits
	}
	mean, typical := genome.Mean(ts)
	return mean, w.Entities[typical]
}

// enter sets up the parts common to spawned and born entities.
func (w *World) enter(e *Entity) {
	w.nextID++
	e.ID = w.nextID
	e.Traits = e.Genome.Traits()
	e.Heading = w.rng.Float64() * 2 * math.Pi
}

func (w *World) growFood() {
	f := Food{X: w.rng.Float64() * w.Config.Width, Y: w.rng.Float64() * w.Config.Height}
	if p := w.Config.Food.Patches; len(p) > 0 {
		f.X, f.Y = w.pointIn(p[w.rng.IntN(len(p))])
	}
	w.Food = append(w.Food, f)
}

// pointIn picks a point in a zone; the square root spreads points evenly.
func (w *World) pointIn(z Zone) (x, y float64) {
	r, a := z.R*math.Sqrt(w.rng.Float64()), w.rng.Float64()*2*math.Pi
	return z.X + r*math.Cos(a), z.Y + r*math.Sin(a)
}

func (w *World) kill(e *Entity, cause string, killer int) {
	e.dead = true
	w.Deaths[cause]++
	w.emit(Event{Kind: "death", ID: e.ID, Other: killer, Cause: cause, Age: e.Age, Children: e.Children})
}

func (w *World) emit(ev Event) {
	if w.OnEvent != nil {
		ev.Tick = w.Tick
		w.OnEvent(ev)
	}
}
