package disease

import "math/rand"

// TransmissionProbability computes the chance that an infectious host transmits
// to a susceptible host at the given distance, accounting for the target's
// resistance (0 = no resistance, 1 = fully resistant).
func TransmissionProbability(p *Pathogen, distance, resistance float64) float64 {
	if p.Range <= 0 || distance > p.Range {
		return 0
	}
	// Linear falloff with distance.
	falloff := 1.0 - distance/p.Range
	if falloff < 0 {
		falloff = 0
	}
	prob := p.Transmissibility * falloff * (1.0 - clamp01(resistance))
	return clamp01(prob)
}

// AttemptTransmission rolls for transmission. If it succeeds it returns a fresh
// Exposed infection for the target; otherwise it returns nil.
func AttemptTransmission(p *Pathogen, distance, targetResistance float64, rng *rand.Rand) *Infection {
	prob := TransmissionProbability(p, distance, targetResistance)
	if prob <= 0 {
		return nil
	}
	if rng.Float64() < prob {
		return NewExposure(p)
	}
	return nil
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
