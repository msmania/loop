// Package genome defines the genes of an entity and how they are inherited.
//
// An entity has two strands, one from each parent. A strand holds one byte per
// gene. A trait is the average of the two strands, scaled to the gene's range.
package genome

import (
	"encoding/hex"
	"fmt"
	"math"
	"math/rand/v2"
)

// The genes, in strand order. Ranges are the same in every field, so that a
// genome means the same thing wherever it lives.
const (
	// Body. Each of these costs energy.
	Size = iota
	Speed
	Vision
	// Behaviour. Weights that decide what an entity does next.
	FoodPull
	MatePull
	Aggression
	Fear
	MateEnergy

	Count
)

// Info describes a gene.
type Info struct {
	Name string  `json:"name"`
	Min  float64 `json:"min"`
	Max  float64 `json:"max"`
	Help string  `json:"help"`
}

// Genes is the table of all genes, indexed by the constants above.
var Genes = [Count]Info{
	Size:       {"size", 0.5, 2, "wins fights and stores more energy"},
	Speed:      {"speed", 0.2, 2, "distance per tick"},
	Vision:     {"vision", 2, 20, "how far it can see"},
	FoodPull:   {"food pull", 0, 1, "urge to go to food when hungry"},
	MatePull:   {"mate pull", 0, 1, "urge to go to a mate when ready"},
	Aggression: {"aggression", 0, 1, "urge to hunt smaller entities when hungry"},
	Fear:       {"fear", 0, 1, "urge to flee from larger entities"},
	MateEnergy: {"mate energy", 0.3, 0.95, "how full it must be before it mates"},
}

const (
	switchProb   = 0.3  // chance per gene that a gamete switches source strand
	mutationProb = 0.05 // chance per gene that a gamete's gene mutates
	mutationStep = 20   // standard deviation of a mutation, in byte units
)

// Strand is one copy of every gene.
type Strand [Count]byte

// Genome is the pair of strands of an entity.
type Genome [2]Strand

// Traits are the expressed values of every gene.
type Traits [Count]float64

// Random returns a genome with every gene chosen uniformly.
func Random(rng *rand.Rand) Genome {
	var g Genome
	for s := range g {
		for i := range g[s] {
			g[s][i] = byte(rng.IntN(256))
		}
	}
	return g
}

// Traits expresses the genome.
func (g Genome) Traits() Traits {
	var t Traits
	for i, info := range Genes {
		mean := (float64(g[0][i]) + float64(g[1][i])) / 2 / 255
		t[i] = info.Min + mean*(info.Max-info.Min)
	}
	return t
}

// Gamete recombines the two strands into the one a child inherits.
func (g Genome) Gamete(rng *rand.Rand, mutate bool) Strand {
	var out Strand
	src := rng.IntN(2)
	for i := range out {
		if i > 0 && rng.Float64() < switchProb {
			src = 1 - src
		}
		out[i] = g[src][i]
		if mutate && rng.Float64() < mutationProb {
			v := float64(out[i]) + rng.NormFloat64()*mutationStep
			out[i] = byte(math.Round(min(max(v, 0), 255)))
		}
	}
	return out
}

// Mean returns the genome whose two strands are both the average of gs.
func Mean(gs []Genome) Genome {
	var out Genome
	if len(gs) == 0 {
		return out
	}
	for i := range Count {
		sum := 0
		for _, g := range gs {
			sum += int(g[0][i]) + int(g[1][i])
		}
		v := byte(math.Round(float64(sum) / float64(2*len(gs))))
		out[0][i], out[1][i] = v, v
	}
	return out
}

// String writes the genome as hex, two digits per gene and one strand after
// the other. If the strands are equal it writes only one.
func (g Genome) String() string {
	a := hex.EncodeToString(g[0][:])
	if g[0] == g[1] {
		return a
	}
	return a + hex.EncodeToString(g[1][:])
}

// Parse reads what String writes.
func Parse(s string) (Genome, error) {
	var g Genome
	b, err := hex.DecodeString(s)
	if err != nil {
		return g, fmt.Errorf("genome %q is not hex", s)
	}
	switch len(b) {
	case Count:
		copy(g[0][:], b)
		copy(g[1][:], b)
	case 2 * Count:
		copy(g[0][:], b[:Count])
		copy(g[1][:], b[Count:])
	default:
		return g, fmt.Errorf("genome must have %d or %d hex digits, got %d", 2*Count, 4*Count, len(s))
	}
	return g, nil
}
