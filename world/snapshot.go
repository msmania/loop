package world

import (
	"bytes"
	"errors"
	"fmt"
	"math/rand/v2"

	"go.yaml.in/yaml/v3"

	"github.com/msmania/loop/genome"
)

// Snapshot is everything needed to continue a world where it was. Change
// SnapshotVersion when an old one can no longer be continued.
type Snapshot struct {
	Version  int            `json:"version"`
	Field    Config         `json:"field"`
	Tick     int            `json:"tick"`
	Births   int            `json:"births"`
	Deaths   map[string]int `json:"deaths"`
	Entities []SavedEntity  `json:"entities"`
	Food     [][2]float64   `json:"food"`
	NextID   int            `json:"next_id"`
	FoodDue  float64        `json:"food_due"`
	Random   []byte         `json:"random"` // state of the random numbers
}

const SnapshotVersion = 3 // 1 had genomes of one byte per trait, 2 had genes that were not proteins

// SavedEntity is an Entity in a Snapshot. Its genome is text.
type SavedEntity struct {
	ID         int     `json:"id"`
	Genome     string  `json:"genome"`
	Generation int     `json:"generation"`
	Parents    [2]int  `json:"parents"`
	Children   int     `json:"children"`
	Age        int     `json:"age"`
	Energy     float64 `json:"energy"`
	X          float64 `json:"x"`
	Y          float64 `json:"y"`
	Heading    float64 `json:"heading"`
	Action     Action  `json:"action"`
	Cooldown   int     `json:"cooldown"`
}

// Snapshot copies the world. Call it between steps.
func (w *World) Snapshot() Snapshot {
	random, err := w.source.MarshalBinary()
	if err != nil {
		panic(err) // PCG never fails
	}
	s := Snapshot{
		Version: SnapshotVersion, Field: w.Config, Tick: w.Tick, Births: w.Births, Deaths: map[string]int{},
		Entities: make([]SavedEntity, len(w.Entities)), Food: make([][2]float64, len(w.Food)),
		NextID: w.nextID, FoodDue: w.foodDue, Random: random,
	}
	for cause, n := range w.Deaths {
		s.Deaths[cause] = n
	}
	for i, e := range w.Entities {
		s.Entities[i] = SavedEntity{e.ID, e.Genome.String(), e.Generation, e.Parents, e.Children, e.Age, e.Energy,
			e.X, e.Y, e.Heading, e.Action, e.cooldown}
	}
	for i, f := range w.Food {
		s.Food[i] = [2]float64{f.X, f.Y}
	}
	return s
}

// Restore continues a snapshot of a field with these settings. It has the same
// future as the world the snapshot was taken from.
func Restore(c Config, s Snapshot) (*World, error) {
	if s.Version != SnapshotVersion {
		return nil, fmt.Errorf("snapshot has version %d, not %d", s.Version, SnapshotVersion)
	}
	if !c.equal(s.Field) {
		return nil, errors.New("snapshot was taken with other settings")
	}
	w := empty(c, &rand.PCG{})
	if err := w.source.UnmarshalBinary(s.Random); err != nil {
		return nil, err
	}
	w.Tick, w.Births, w.nextID, w.foodDue = s.Tick, s.Births, s.NextID, s.FoodDue
	for cause, n := range s.Deaths {
		w.Deaths[cause] = n
	}
	inside := func(x, y float64) bool { return x >= 0 && y >= 0 && x <= c.Width && y <= c.Height }
	for _, e := range s.Entities {
		g, err := genome.Parse(e.Genome)
		if err != nil {
			return nil, err
		}
		if !inside(e.X, e.Y) {
			return nil, fmt.Errorf("#%d is outside the field", e.ID)
		}
		w.Entities = append(w.Entities, &Entity{
			ID: e.ID, Parents: e.Parents, Generation: e.Generation, Genome: g, Traits: g.Traits(),
			X: e.X, Y: e.Y, Heading: e.Heading, Energy: e.Energy, Age: e.Age, Children: e.Children,
			Action: e.Action, cooldown: e.Cooldown,
		})
	}
	for _, f := range s.Food {
		if !inside(f[0], f[1]) {
			return nil, errors.New("food is outside the field")
		}
		w.Food = append(w.Food, Food{X: f[0], Y: f[1]})
	}
	return w, nil
}

// equal compares what a field file would say, so that no patches and an empty
// list of patches are the same.
func (c Config) equal(o Config) bool {
	a, errA := yaml.Marshal(c)
	b, errB := yaml.Marshal(o)
	return errA == nil && errB == nil && bytes.Equal(a, b)
}
