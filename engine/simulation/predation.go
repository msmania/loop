package simulation

import (
	"alife-engine/entity"
	"alife-engine/wire"
)

// isPredator reports whether the entity's diet allows it to hunt.
func (s *Simulation) isPredator(e *entity.Entity) bool {
	pr := s.Rules.Predation
	if pr.DietTrait == "" {
		return true
	}
	diet := e.TraitEnum(pr.DietTrait)
	for _, d := range pr.PredatorDiets {
		if d == diet {
			return true
		}
	}
	return false
}

// predation resolves a directional hunt where predator may eat prey. Returns
// true if the prey was killed.
func (s *Simulation) predation(predator, prey *entity.Entity) bool {
	pr := s.Rules.Predation
	if !pr.Enabled || !s.isPredator(predator) {
		return false
	}
	// A predator does not eat another predator of the same or larger size class.
	predSize := predator.TraitNum(pr.SizeTrait)
	preySize := prey.TraitNum(pr.SizeTrait)
	if s.isPredator(prey) && preySize >= predSize {
		return false
	}

	// Escape chance from relative speed and prey camouflage.
	predSpeed := predator.TraitNum(pr.SpeedTrait)
	preySpeed := prey.TraitNum(pr.SpeedTrait)
	camo := prey.TraitNum(pr.CamouflageTrait)
	escape := clamp01(0.3 + (preySpeed - predSpeed) + camo*0.5)
	// Larger predators are harder to escape.
	if predSize > preySize {
		escape *= preySize / (predSize + 1e-9)
	}
	if s.RNG.Float64() < escape {
		return false // prey got away
	}

	// Successful kill: predator gains a fraction of the prey's worth.
	gain := pr.EnergyGainFactor * (prey.Energy + preySize)
	predator.Energy += gain
	s.clampEnergy(predator)
	s.emit(wire.Event{
		K:    "predation",
		Pred: predator.UUID,
		Prey: prey.UUID,
		X:    prey.X,
		Y:    prey.Y,
	})
	s.kill(prey, "predation")
	return true
}

func clamp01(v float64) float64 {
	if v < 0 {
		return 0
	}
	if v > 1 {
		return 1
	}
	return v
}
