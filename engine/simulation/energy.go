package simulation

import (
	"math"

	"alife-engine/disease"
	"alife-engine/entity"
	"alife-engine/events"
	"alife-engine/wire"
)

// clampEnergy keeps energy within [0, max].
func (s *Simulation) clampEnergy(e *entity.Entity) {
	if e.Energy < 0 {
		e.Energy = 0
	}
	if s.Rules.Energy.Max > 0 && e.Energy > s.Rules.Energy.Max {
		e.Energy = s.Rules.Energy.Max
	}
}

// move displaces each entity by a random step scaled by its speed trait, charges
// the movement energy cost, and keeps it inside the world bounds.
func (s *Simulation) move(living []*entity.Entity) {
	w, h := s.Rules.World.Width, s.Rules.World.Height
	for _, e := range living {
		if !e.Alive {
			continue
		}
		speed := e.TraitNum(s.Rules.Energy.SpeedTrait)
		if speed <= 0 {
			speed = 0.1
		}
		angle := s.RNG.Float64() * 2 * math.Pi
		dist := s.RNG.Float64() * speed
		e.X += math.Cos(angle) * dist
		e.Y += math.Sin(angle) * dist
		// Reflect at the world edges.
		e.X = reflect(e.X, w)
		e.Y = reflect(e.Y, h)
		e.Energy -= s.Rules.Energy.MoveCost * dist
	}
}

func reflect(v, max float64) float64 {
	if max <= 0 {
		return 0
	}
	for v < 0 || v > max {
		if v < 0 {
			v = -v
		}
		if v > max {
			v = 2*max - v
		}
	}
	return v
}

// stepEnergy applies metabolism, ambient food, aging, and resolves starvation /
// old-age death.
func (s *Simulation) stepEnergy(living []*entity.Entity, mods events.EnvModifiers, st *Stats) {
	er := s.Rules.Energy
	for _, e := range living {
		if !e.Alive {
			continue
		}
		metab := e.TraitNum(er.MetabolismTrait) // expected ~0..1
		decay := er.BaseDecay*(1.0+metab) + mods.ExtraDecay
		e.Energy -= decay

		// Ambient food: only foragers (herbivores/omnivores) benefit.
		if s.canForage(e) {
			e.Energy += er.FoodPerTick * mods.FoodMultiplier
		}

		// Infection energy drain (post-progression state).
		e.Energy -= e.Infection.EnergyDrain()

		s.clampEnergy(e)

		e.Age++
		if e.MatingCooldown > 0 {
			e.MatingCooldown--
		}

		if e.Energy <= 0 {
			s.kill(e, "starvation")
		} else if er.MaxAge > 0 && e.Age > er.MaxAge {
			s.kill(e, "age")
		}
	}
}

// canForage reports whether the entity gains ambient food. Carnivores do not.
func (s *Simulation) canForage(e *entity.Entity) bool {
	dietTrait := s.Rules.Predation.DietTrait
	if dietTrait == "" {
		return true
	}
	diet := e.TraitEnum(dietTrait)
	if diet == "" {
		return true
	}
	for _, d := range s.Rules.Predation.PredatorDiets {
		if d == diet {
			// Pure predators do not forage; omnivores (also listed) still do, so
			// only block when the diet is exclusively predatory.
			if diet == "carnivore" {
				return false
			}
		}
	}
	return true
}

// stepDiseases performs transmission from infectious hosts to nearby susceptible
// hosts, then advances every infection's SEIRD state machine.
func (s *Simulation) stepDiseases(living []*entity.Entity, st *Stats) {
	// Collect currently infectious hosts before any new infections are applied,
	// so freshly infected entities do not transmit on the same tick.
	type src struct {
		idx int
		e   *entity.Entity
	}
	var sources []src
	for i, e := range living {
		if e.Alive && e.Infection.IsInfectious() {
			sources = append(sources, src{idx: i, e: e})
		}
	}

	resTrait := s.Rules.Disease.ResistanceTrait
	for _, sc := range sources {
		p := sc.e.Infection.Pathogen
		s.Grid.NeighborsWithDist(sc.e.X, sc.e.Y, p.Range, sc.idx, func(j int, dist float64) {
			target := living[j]
			if !target.Alive || target.Infection.Immune() {
				return
			}
			resistance := 0.0
			if resTrait != "" {
				resistance = target.TraitNum(resTrait)
			}
			if inf := disease.AttemptTransmission(p, dist, resistance, s.RNG); inf != nil {
				target.Infection = inf
				s.emit(wire.Event{
					K:    "infect",
					Src:  sc.e.UUID,
					Dst:  target.UUID,
					Path: p.Name,
					X:    target.X,
					Y:    target.Y,
				})
			}
		})
	}

	// Progress all infections.
	for _, e := range living {
		if !e.Alive || e.Infection == nil {
			continue
		}
		if died := e.Infection.Step(s.RNG); died {
			s.kill(e, "disease")
		}
	}
}
