package world

import (
	"encoding/json"
	"path/filepath"
	"reflect"
	"testing"

	"github.com/msmania/loop/genome"
)

// The first version of this project went extinct with every seed. The seeds
// and ticks are few to keep this fast; use "loop run" for a real check.
func TestEveryFieldKeepsALivingPopulation(t *testing.T) {
	paths, _ := filepath.Glob("../fields/*.yaml")
	if len(paths) == 0 {
		t.Fatal("no field files")
	}
	for _, path := range paths {
		c, err := Load(path)
		if err != nil {
			t.Fatal(err)
		}
		for seed := range uint64(2) {
			w := New(c, seed)
			w.Spawn(c.Population, nil)
			for range 3000 {
				w.Step()
			}
			if len(w.Entities) < 20 {
				t.Errorf("%s, seed %d: only %d alive", c.Name, seed, len(w.Entities))
			}
		}
	}
}

func TestSameSeedGivesSameHistory(t *testing.T) {
	history := func() (events []Event, w *World) {
		w = New(Default(), 7)
		w.OnEvent = func(e Event) { events = append(events, e) }
		w.Spawn(200, nil)
		for range 500 {
			w.Step()
		}
		return events, w
	}
	ea, a := history()
	eb, b := history()
	if !reflect.DeepEqual(ea, eb) || !reflect.DeepEqual(a.Entities, b.Entities) {
		t.Error("two runs with the same seed differ")
	}
}

func TestRestoredWorldHasTheSameFuture(t *testing.T) {
	a := New(Default(), 7)
	a.Spawn(200, nil)
	for range 300 {
		a.Step()
	}
	data, err := json.Marshal(a.Snapshot())
	if err != nil {
		t.Fatal(err)
	}
	var s Snapshot
	if err := json.Unmarshal(data, &s); err != nil {
		t.Fatal(err)
	}
	b, err := Restore(Default(), s)
	if err != nil {
		t.Fatal(err)
	}
	for range 300 {
		a.Step()
		b.Step()
	}
	if !reflect.DeepEqual(a.Snapshot(), b.Snapshot()) {
		t.Error("the restored world took another course")
	}
	other := Default()
	other.Food.Energy++
	if _, err := Restore(other, s); err == nil {
		t.Error("continued a snapshot with other settings")
	}
}

func TestStepKeepsTheBooks(t *testing.T) {
	const spawned = 200
	w := New(Default(), 3)
	w.Spawn(spawned, nil)
	for range 1000 {
		w.Step()
		deaths := 0
		for _, n := range w.Deaths {
			deaths += n
		}
		if len(w.Entities) != spawned+w.Births-deaths {
			t.Fatalf("tick %d: %d alive, but %d births and %d deaths", w.Tick, len(w.Entities), w.Births, deaths)
		}
		for _, e := range w.Entities {
			if e.X < 0 || e.X > w.Config.Width || e.Y < 0 || e.Y > w.Config.Height {
				t.Fatalf("tick %d: #%d left the field", w.Tick, e.ID)
			}
			if e.Energy <= 0 || e.Energy > w.Capacity(e) {
				t.Fatalf("tick %d: #%d has energy %f", w.Tick, e.ID, e.Energy)
			}
		}
	}
	if w.Births == 0 || w.Deaths[Starved] == 0 || w.Deaths[Killed] == 0 {
		t.Errorf("a cause never happened: births %d, deaths %v", w.Births, w.Deaths)
	}
}

// Anyone who may edit fields can enter settings like these. They must not take
// the server down.
func TestGenerousFieldStaysBounded(t *testing.T) {
	c := Default()
	c.Food.Max, c.Food.PerTick, c.Food.Energy = 5000, 1000, 10000
	c.Cost.Base, c.Cost.Size, c.Cost.Vision, c.Cost.Move = 0, 0, 0, 0
	c.Mating.Age, c.Mating.Cooldown, c.Fight.Damage = 0, 0, 0
	if err := c.Validate(); err != nil {
		t.Fatal(err)
	}
	w := New(c, 1)
	w.Spawn(c.Population, nil)
	for range 100 {
		w.Step()
	}
	if n := len(w.Entities); n != MaxAlive {
		t.Errorf("%d alive, want the limit of %d", n, MaxAlive)
	}
}

func TestMatingCreatesNoEnergy(t *testing.T) {
	w := New(Default(), 1)
	w.Spawn(2, nil)
	a, b := w.Entities[0], w.Entities[1]
	a.Energy, b.Energy = w.Capacity(a), w.Capacity(b)
	before := a.Energy + b.Energy
	w.mate(a, b)
	if after := a.Energy + b.Energy + w.newborn[0].Energy; after > before+1e-9 {
		t.Errorf("energy grew from %f to %f", before, after)
	}
}

func TestDecide(t *testing.T) {
	c := Default()
	c.Food.Max = 0
	// Two entities 2 apart; the first is half full and too young to mate.
	for name, tc := range map[string]struct {
		mySize, otherSize, aggression, fear byte
		want                                Action
	}{
		"hunts a smaller one":            {200, 50, 255, 255, Hunt},
		"flees a larger one":             {50, 200, 255, 255, Flee},
		"ignores a larger one if brave":  {50, 200, 255, 0, Wander},
		"ignores a smaller one if tame":  {200, 50, 0, 255, Wander},
		"does not hunt one of same size": {100, 100, 255, 255, Wander},
	} {
		w := New(c, 1)
		w.Spawn(2, nil)
		me, other := w.Entities[0], w.Entities[1]
		var s genome.Strand
		s[genome.Vision], s[genome.Aggression], s[genome.Fear], s[genome.Size] = 255, tc.aggression, tc.fear, tc.mySize
		me.Traits = genome.Genome{s, s}.Traits()
		s[genome.Size] = tc.otherSize
		other.Traits = genome.Genome{s, s}.Traits()
		me.Energy = w.Capacity(me) / 2
		me.X, me.Y, other.X, other.Y = 100, 100, 102, 100
		for i, e := range w.Entities {
			w.entityGrid.add(i, e.X, e.Y)
		}
		if got := w.decide(me).action; got != tc.want {
			t.Errorf("%s: action %d, want %d", name, got, tc.want)
		}
	}
}
