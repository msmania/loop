package disease

import "math/rand"

// State is a node in the SEIRD compartmental model.
type State int

const (
	Susceptible State = iota
	Exposed           // infected, not yet infectious (incubating)
	Infectious
	Recovered // immune (possibly temporarily)
	Dead
)

func (s State) String() string {
	switch s {
	case Susceptible:
		return "S"
	case Exposed:
		return "E"
	case Infectious:
		return "I"
	case Recovered:
		return "R"
	case Dead:
		return "D"
	default:
		return "?"
	}
}

// Infection tracks a single host's progression through the SEIRD states for a
// specific pathogen.
type Infection struct {
	Pathogen *Pathogen
	State    State
	// TicksInState counts ticks spent in the current state.
	TicksInState int
}

// NewExposure creates an infection in the Exposed state.
func NewExposure(p *Pathogen) *Infection {
	return &Infection{Pathogen: p, State: Exposed}
}

// IsInfectious reports whether the host can currently transmit.
func (inf *Infection) IsInfectious() bool {
	return inf != nil && inf.State == Infectious
}

// EnergyDrain returns the per-tick energy cost imposed by the infection.
func (inf *Infection) EnergyDrain() float64 {
	if inf == nil || inf.State != Infectious {
		return 0
	}
	return inf.Pathogen.Virulence
}

// Step advances the infection state machine by one tick. It returns true if the
// host died this tick. rng resolves the recovery-vs-death outcome.
func (inf *Infection) Step(rng *rand.Rand) (died bool) {
	if inf == nil {
		return false
	}
	inf.TicksInState++
	p := inf.Pathogen
	switch inf.State {
	case Exposed:
		if inf.TicksInState >= p.IncubationTicks {
			inf.State = Infectious
			inf.TicksInState = 0
		}
	case Infectious:
		if inf.TicksInState >= p.InfectiousTicks {
			if rng.Float64() < p.Lethality {
				inf.State = Dead
				inf.TicksInState = 0
				return true
			}
			inf.State = Recovered
			inf.TicksInState = 0
		}
	case Recovered:
		// Temporary immunity wanes back to susceptible.
		if p.ImmunityTicks > 0 && inf.TicksInState >= p.ImmunityTicks {
			inf.State = Susceptible
			inf.TicksInState = 0
		}
	}
	return false
}

// Immune reports whether the host is currently protected from new infection.
func (inf *Infection) Immune() bool {
	if inf == nil {
		return false
	}
	switch inf.State {
	case Exposed, Infectious, Recovered:
		return true
	default:
		return false
	}
}
