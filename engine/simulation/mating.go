package simulation

import (
	"math"

	"alife-engine/entity"
	"alife-engine/genome"
	"alife-engine/lethal"
	"alife-engine/wire"
)

// interactionRadius returns the largest enabled interaction range, used as the
// neighbor-query radius.
func (s *Simulation) interactionRadius() float64 {
	r := 0.0
	if s.Rules.Combat.Enabled {
		r = math.Max(r, s.Rules.Combat.Range)
	}
	if s.Rules.Mating.Enabled {
		r = math.Max(r, s.Rules.Mating.Range)
	}
	if s.Rules.Predation.Enabled {
		r = math.Max(r, s.Rules.Predation.Range)
	}
	return r
}

// interactions runs predation, combat, and mating over neighbor pairs. Newborns
// are accumulated and returned rather than added mid-iteration. st.Births is
// incremented per successful birth.
func (s *Simulation) interactions(living []*entity.Entity, st *Stats) []*entity.Entity {
	radius := s.interactionRadius()
	if radius <= 0 {
		return nil
	}
	var born []*entity.Entity

	for i, e := range living {
		if !e.Alive {
			continue
		}
		s.Grid.NeighborsWithDist(e.X, e.Y, radius, i, func(j int, dist float64) {
			other := living[j]
			if !e.Alive || !other.Alive {
				return
			}

			// Predation is directional: e attempts to eat other.
			if s.Rules.Predation.Enabled && dist <= s.Rules.Predation.Range {
				if s.predation(e, other) {
					return // other is dead; no further interaction with it
				}
			}

			// Combat and mating are symmetric; process each unordered pair once.
			if i < j {
				if s.Rules.Combat.Enabled && dist <= s.Rules.Combat.Range {
					s.combat(e, other)
				}
				if e.Alive && other.Alive && s.Rules.Mating.Enabled && dist <= s.Rules.Mating.Range {
					if child := s.mate(e, other); child != nil {
						born = append(born, child)
						st.Births++
					}
				}
			}
		})
	}
	return born
}

// canMate reports whether an entity meets the baseline reproductive conditions.
func (s *Simulation) canMate(e *entity.Entity) bool {
	mr := s.Rules.Mating
	return e.Alive &&
		e.Age >= mr.MaturityAge &&
		e.MatingCooldown == 0 &&
		e.Energy >= mr.EnergyThreshold
}

// gamete produces a recombined, mutated haploid genome from a parent's diploid
// pair.
func (s *Simulation) gamete(parent *entity.Entity) genome.Genome {
	g := genome.Crossover(&parent.GenomeA, &parent.GenomeB, s.crossover, s.RNG)
	genome.Mutate(&g, s.mutation, s.RNG)
	return g
}

// mate attempts reproduction between two parents. Returns the offspring, or nil
// if mating fails or the offspring is non-viable (lethal genotype). Energy and
// cooldown costs are charged to both parents on any mating attempt that passes
// the eligibility and fertility checks.
func (s *Simulation) mate(a, b *entity.Entity) *entity.Entity {
	mr := s.Rules.Mating
	if !s.canMate(a) || !s.canMate(b) {
		return nil
	}
	if !mr.SameSexAllowed && a.Sex == b.Sex {
		return nil
	}

	// Fertility gate: average of both parents' fertility traits.
	fert := (a.TraitNum(mr.FertilityTrait) + b.TraitNum(mr.FertilityTrait)) / 2
	if s.RNG.Float64() >= fert {
		return nil
	}

	// Charge reproductive cost and set cooldowns regardless of viability.
	a.Energy -= mr.EnergyCost
	b.Energy -= mr.EnergyCost
	a.MatingCooldown = mr.Cooldown
	b.MatingCooldown = mr.Cooldown
	s.clampEnergy(a)
	s.clampEnergy(b)

	child := &entity.Entity{
		ID:         s.Pop.NextID(),
		UUID:       s.newUUID(),
		Alive:      true,
		GenomeA:    s.gamete(a),
		GenomeB:    s.gamete(b),
		Generation: maxInt(a.Generation, b.Generation) + 1,
		ParentA:    a.UUID,
		ParentB:    b.UUID,
		PoolID:     inheritPool(a, b),
		OwnerID:    inheritOwner(a, b),
	}
	if s.RNG.Intn(2) == 1 {
		child.Sex = entity.Male
	}
	child.Express(s.Traits)

	// Lethal / deleterious gene evaluation.
	res := lethal.Check(s.Traits, child)
	if res.Lethal {
		return nil // stillborn
	}

	// Position the child near the parents' midpoint with jitter.
	child.X = reflect((a.X+b.X)/2+(s.RNG.Float64()-0.5)*2, s.Rules.World.Width)
	child.Y = reflect((a.Y+b.Y)/2+(s.RNG.Float64()-0.5)*2, s.Rules.World.Height)

	// Starting energy, reduced by surviving deleterious genes.
	child.Energy = mr.OffspringEnergy * (1.0 - res.FitnessPenalty)
	s.clampEnergy(child)

	s.emit(wire.Event{
		K:       "birth",
		ID:      child.UUID,
		A:       a.UUID,
		B:       b.UUID,
		ParentA: a.UUID,
		ParentB: b.UUID,
		Gen:     child.Generation,
		Owner:   child.OwnerID,
		Diet:    child.TraitEnum(s.Rules.Predation.DietTrait),
		X:       child.X,
		Y:       child.Y,
	})
	return child
}

// inheritOwner picks an offspring's owner: parent A's owner if set, else B's, so
// a child of a player-owned line stays attributed to that player.
func inheritOwner(a, b *entity.Entity) string {
	if a.OwnerID != "" {
		return a.OwnerID
	}
	return b.OwnerID
}

// inheritPool picks the spawn pool an offspring descends from (parent A wins).
func inheritPool(a, b *entity.Entity) string {
	if a.PoolID != "" {
		return a.PoolID
	}
	return b.PoolID
}

func maxInt(a, b int) int {
	if a > b {
		return a
	}
	return b
}
