package events

import (
	"math/rand"

	"alife-engine/disease"
	"alife-engine/entity"
)

// Kind enumerates environmental event types.
const (
	KindFamine     = "famine"     // reduces ambient food for a duration
	KindPlague     = "plague"     // seeds a pathogen into the population
	KindBottleneck = "bottleneck" // culls a random fraction of the population
	KindBloom      = "bloom"      // boosts ambient food for a duration
)

// EventRule is a configurable environmental trigger loaded from rules.yaml.
type EventRule struct {
	Name        string  `yaml:"name"`
	Kind        string  `yaml:"kind"`
	Probability float64 `yaml:"probability"` // per-tick trigger chance within the window
	StartTick   int     `yaml:"start_tick"`
	EndTick     int     `yaml:"end_tick"`  // 0 = unbounded
	Duration    int     `yaml:"duration"`  // ticks a continuous effect persists
	Magnitude   float64 `yaml:"magnitude"` // effect strength (interpretation depends on Kind)
	Pathogen    string  `yaml:"pathogen"`  // for plague
	Count       int     `yaml:"count"`     // entities affected (plague seeds)
}

// EnvModifiers are the per-tick environmental multipliers produced by active
// continuous events. They are consumed by the energy step.
type EnvModifiers struct {
	FoodMultiplier float64
	ExtraDecay     float64
}

// DefaultModifiers returns the neutral environment.
func DefaultModifiers() EnvModifiers {
	return EnvModifiers{FoodMultiplier: 1.0, ExtraDecay: 0}
}

// activeEffect tracks a continuous event still in progress.
type activeEffect struct {
	kind      string
	magnitude float64
	until     int // tick at which the effect ends (exclusive)
}

// Manager evaluates event rules each tick and tracks continuous effects.
type Manager struct {
	rules   []EventRule
	active  []activeEffect
	dreg    *disease.Registry
	Trigger func(name string)                    // optional callback when an event fires
	OnKill  func(e *entity.Entity, cause string) // optional sink for event-caused deaths
}

// NewManager builds an event manager.
func NewManager(rules []EventRule, dreg *disease.Registry) *Manager {
	return &Manager{rules: rules, dreg: dreg}
}

func inWindow(r EventRule, tick int) bool {
	if tick < r.StartTick {
		return false
	}
	if r.EndTick > 0 && tick > r.EndTick {
		return false
	}
	return true
}

// Step evaluates all rules for the given tick, applies instantaneous effects to
// the population, and returns the aggregate environmental modifiers from active
// continuous effects.
func (m *Manager) Step(tick int, pop *entity.Population, rng *rand.Rand) EnvModifiers {
	// Trigger new events.
	for _, r := range m.rules {
		if !inWindow(r, tick) {
			continue
		}
		if rng.Float64() >= r.Probability {
			continue
		}
		m.fire(r, tick, pop, rng)
	}

	// Aggregate continuous modifiers and prune expired effects.
	mods := DefaultModifiers()
	kept := m.active[:0]
	for _, eff := range m.active {
		if tick >= eff.until {
			continue
		}
		switch eff.kind {
		case KindFamine:
			mods.FoodMultiplier *= eff.magnitude
		case KindBloom:
			mods.FoodMultiplier *= eff.magnitude
		}
		kept = append(kept, eff)
	}
	for i := len(kept); i < len(m.active); i++ {
		m.active[i] = activeEffect{}
	}
	m.active = kept
	return mods
}

// fire applies a single triggered event.
func (m *Manager) fire(r EventRule, tick int, pop *entity.Population, rng *rand.Rand) {
	if m.Trigger != nil {
		m.Trigger(r.Name)
	}
	switch r.Kind {
	case KindFamine:
		mag := r.Magnitude
		if mag <= 0 {
			mag = 0.2
		}
		m.active = append(m.active, activeEffect{kind: KindFamine, magnitude: mag, until: tick + maxInt(1, r.Duration)})
	case KindBloom:
		mag := r.Magnitude
		if mag <= 0 {
			mag = 2.0
		}
		m.active = append(m.active, activeEffect{kind: KindBloom, magnitude: mag, until: tick + maxInt(1, r.Duration)})
	case KindBottleneck:
		frac := r.Magnitude
		if frac <= 0 {
			frac = 0.5
		}
		for _, e := range pop.Entities {
			if e.Alive && rng.Float64() < frac {
				m.kill(e, KindBottleneck)
			}
		}
	case KindPlague:
		if m.dreg == nil {
			return
		}
		p := m.dreg.ByName(r.Pathogen)
		if p == nil {
			return
		}
		living := pop.Living()
		count := r.Count
		if count <= 0 {
			count = 1
		}
		rng.Shuffle(len(living), func(i, j int) { living[i], living[j] = living[j], living[i] })
		for i := 0; i < count && i < len(living); i++ {
			if living[i].Infection == nil {
				living[i].Infection = disease.NewExposure(p)
			}
		}
	}
}

// kill routes a death through the OnKill sink (so a cause/event is emitted) or
// falls back to a plain kill when no sink is registered.
func (m *Manager) kill(e *entity.Entity, cause string) {
	if m.OnKill != nil {
		m.OnKill(e, cause)
		return
	}
	e.Kill()
}

func maxInt(a, b int) int {
	if a > b {
		return a
	}
	return b
}
