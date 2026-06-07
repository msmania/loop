package simulation

import (
	"alife-engine/entity"
	"alife-engine/wire"
)

// combatPower estimates an entity's fighting strength.
func (s *Simulation) combatPower(e *entity.Entity) float64 {
	cr := s.Rules.Combat
	str := e.TraitNum(cr.StrengthTrait)
	size := e.TraitNum(cr.SizeTrait)
	// Strength dominates, size contributes, energy modulates condition.
	base := str*0.6 + size*0.4
	condition := 0.5 + 0.5*energyFraction(e, s.Rules.Energy.Max)
	return base * condition
}

// energyFraction returns energy as a fraction of the configured max (0..1).
func energyFraction(e *entity.Entity, max float64) float64 {
	if max <= 0 {
		return 1
	}
	f := e.Energy / max
	if f < 0 {
		return 0
	}
	if f > 1 {
		return 1
	}
	return f
}

// combat resolves a fight between two entities. A fight only happens if at least
// one of them is aggressive enough. The loser takes damage (and may die); the
// winner siphons a portion of the spoils.
func (s *Simulation) combat(a, b *entity.Entity) {
	cr := s.Rules.Combat
	if !cr.Enabled {
		return
	}
	aggA := a.TraitNum(cr.AggressionTrait)
	aggB := b.TraitNum(cr.AggressionTrait)
	if aggA < cr.AggressionMin && aggB < cr.AggressionMin {
		return // neither is willing to fight
	}

	pa := s.combatPower(a) + s.RNG.Float64()*0.25
	pb := s.combatPower(b) + s.RNG.Float64()*0.25

	winner, loser := a, b
	if pb > pa {
		winner, loser = b, a
	}

	loser.Energy -= cr.Damage
	winner.Energy += cr.Damage * 0.5
	s.clampEnergy(winner)

	s.emit(wire.Event{
		K:   "combat",
		A:   a.UUID,
		B:   b.UUID,
		Win: winner.UUID,
		X:   loser.X,
		Y:   loser.Y,
	})

	if loser.Energy <= 0 {
		s.kill(loser, "combat")
	}
}
