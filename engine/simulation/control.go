package simulation

import (
	"alife-engine/disease"
	"alife-engine/entity"
	"alife-engine/spatial"
	"alife-engine/spawn"
	"alife-engine/wire"
)

// ---- Spawn-pool control (called from the sim goroutine, between ticks) ---- //

// UpsertPool adds or updates a spawn pool from a spec. Returns an error if the
// genome payload is malformed.
func (s *Simulation) UpsertPool(spec wire.PoolSpec) error {
	return s.Spawn.Upsert(spec, spawn.World{Width: s.Rules.World.Width, Height: s.Rules.World.Height})
}

// RemovePool deletes a spawn pool by id.
func (s *Simulation) RemovePool(id string) { s.Spawn.Remove(id) }

// SeedNow forces an immediate burst of founders from a pool. The births are
// announced in the next tick's frame.
func (s *Simulation) SeedNow(id string, count int) {
	founders := s.Spawn.SeedNow(id, count, s.Pop, s.RNG, s.seedParams())
	for _, e := range founders {
		s.initFounder(e)
	}
}

// Reset clears the live population and all spawn pools but preserves the tick
// counter (the shared world keeps a monotonic history). It does NOT emit per
// entity death events — the API marks live entities dead in its own store.
func (s *Simulation) Reset() {
	s.Pop = entity.NewPopulation()
	s.Spawn.Clear()
	s.Grid = spatial.NewGrid(s.Rules.World.Width, s.Rules.World.Height, s.Rules.World.CellSize)
	s.curEvents = s.curEvents[:0]
}

// ---- Snapshot / status (built on the sim goroutine, handed to publisher) ---- //

// EntityCount returns the number of living entities.
func (s *Simulation) EntityCount() int { return s.Pop.AliveCount() }

// PoolLiveCounts returns the living count per spawn pool.
func (s *Simulation) PoolLiveCounts() map[string]int { return s.Spawn.LiveCounts() }

// BuildSnapshot produces a full position snapshot of all living entities. It is
// called on the sim goroutine and returns a value-copied slice safe to hand to
// the publisher goroutine.
func (s *Simulation) BuildSnapshot() []wire.EntitySnap {
	maxE := s.Rules.Energy.Max
	dietTrait := s.Rules.Predation.DietTrait
	sizeTrait := s.Rules.Predation.SizeTrait
	out := make([]wire.EntitySnap, 0, s.Pop.AliveCount())
	for _, e := range s.Pop.Entities {
		if !e.Alive {
			continue
		}
		ef := 1.0
		if maxE > 0 {
			ef = e.Energy / maxE
			if ef < 0 {
				ef = 0
			} else if ef > 1 {
				ef = 1
			}
		}
		out = append(out, wire.EntitySnap{
			ID:    e.UUID,
			X:     e.X,
			Y:     e.Y,
			E:     ef,
			G:     e.Generation,
			Diet:  e.TraitEnum(dietTrait),
			Sex:   int(e.Sex),
			Inf:   seirdState(e),
			Sz:    e.TraitNum(sizeTrait),
			Owner: e.OwnerID,
		})
	}
	return out
}

// seirdState maps an entity's infection to the SEIRD integer (0=S..4=D).
func seirdState(e *entity.Entity) int {
	if e.Infection == nil {
		return int(disease.Susceptible)
	}
	return int(e.Infection.State)
}
