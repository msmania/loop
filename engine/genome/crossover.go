package genome

import "math/rand"

// CrossoverConfig tunes gene-granular recombination.
type CrossoverConfig struct {
	GeneSwitchProb float64 // per-gene probability of switching the source strand
	SuppressMult   float64 // multiplier applied at a crossover-suppressor gene
}

// DefaultCrossoverConfig returns moderate recombination with strong suppression.
func DefaultCrossoverConfig() CrossoverConfig {
	return CrossoverConfig{GeneSwitchProb: 0.3, SuppressMult: 0.1}
}

// Crossover produces a recombined gamete from a parent's two strands. It walks
// both gene lists with two cursors, emitting genes from the active source and
// switching source at crossover points (a suppressor gene lowers that chance).
// When one strand is exhausted the walk continues from the other, so the gamete
// length varies with where crossovers fall and how the strands differ.
func Crossover(a, b *Genome, cfg CrossoverConfig, rng *rand.Rand) Genome {
	ga := a.Genes()
	gb := b.Genes()

	out := make([]Gene, 0, len(ga))
	src := 0 // 0 = a, 1 = b
	if rng.Intn(2) == 1 {
		src = 1
	}
	ia, ib := 0, 0
	for ia < len(ga) || ib < len(gb) {
		var gene Gene
		switch {
		case src == 0 && ia < len(ga):
			gene = ga[ia]
			ia++
		case src == 1 && ib < len(gb):
			gene = gb[ib]
			ib++
		default:
			src = 1 - src // active source exhausted; draw from the other
			continue
		}
		out = append(out, cloneGene(gene))

		p := cfg.GeneSwitchProb
		if gene.SuppressesCrossover() {
			p *= cfg.SuppressMult
		}
		if rng.Float64() < p {
			src = 1 - src
		}
	}
	return FromGenes(a.Version(), out)
}
