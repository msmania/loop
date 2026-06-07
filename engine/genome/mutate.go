package genome

import "math/rand"

// MutationConfig holds point and structural mutation parameters.
type MutationConfig struct {
	// Point mutation: per-bit flip probabilities in coding genes vs introns.
	PointExonRate   float64
	PointIntronRate float64
	// ActivatedIntronUsesExonRate makes activation-flagged introns mutate at the
	// (higher) coding rate, modelling an intron becoming coding.
	ActivatedIntronUsesExonRate bool

	// Structural mutation: per-gamete probabilities.
	DupProb      float64 // duplicate a random gene (copy-number gain)
	DelProb      float64 // delete a random gene (copy-number loss)
	InsProb      float64 // insert a fresh random intron
	ActivateProb float64 // an activation-flagged intron adopts a random coding id

	MaxGenes  int      // hard cap on gene count (0 = unlimited)
	CodingIDs []uint16 // coding gene ids available for intron activation (gene birth)
}

// DefaultMutationConfig applies higher point pressure to introns than coding
// genes and modest structural rates.
func DefaultMutationConfig() MutationConfig {
	return MutationConfig{
		PointExonRate:               0.001,
		PointIntronRate:             0.01,
		ActivatedIntronUsesExonRate: true,
		DupProb:                     0.01,
		DelProb:                     0.01,
		InsProb:                     0.02,
		ActivateProb:                0.005,
		MaxGenes:                    64,
	}
}

func (c MutationConfig) pointRate(gn Gene) float64 {
	if gn.IsIntron() {
		if c.ActivatedIntronUsesExonRate && gn.Activated() {
			return c.PointExonRate
		}
		return c.PointIntronRate
	}
	return c.PointExonRate
}

// Mutate applies point and structural mutations to a strand in place. It is meant
// to run on a freshly produced gamete (see Crossover), never on a shared parent
// strand.
func Mutate(g *Genome, cfg MutationConfig, rng *rand.Rand) {
	genes := g.GenesCopy()

	// Point mutation: flip payload bits at the region-appropriate rate.
	for gi := range genes {
		rate := cfg.pointRate(genes[gi])
		if rate <= 0 {
			continue
		}
		for bi := range genes[gi].Payload {
			for bit := 0; bit < 8; bit++ {
				if rng.Float64() < rate {
					genes[gi].Payload[bi] ^= 1 << uint(bit)
				}
			}
		}
	}

	// Structural mutation.
	if len(genes) > 0 && rng.Float64() < cfg.DelProb {
		i := rng.Intn(len(genes))
		genes = append(genes[:i], genes[i+1:]...)
	}
	if len(genes) > 0 && rng.Float64() < cfg.DupProb && underCap(genes, cfg) {
		i := rng.Intn(len(genes))
		genes = append(genes, cloneGene(genes[i]))
	}
	if rng.Float64() < cfg.InsProb && underCap(genes, cfg) {
		genes = append(genes, randomIntron(rng))
	}
	if cfg.ActivateProb > 0 && len(cfg.CodingIDs) > 0 && rng.Float64() < cfg.ActivateProb {
		for gi := range genes {
			if genes[gi].IsIntron() && genes[gi].Activated() {
				genes[gi].ID = cfg.CodingIDs[rng.Intn(len(cfg.CodingIDs))]
				break
			}
		}
	}

	*g = FromGenes(g.Version(), genes)
}

func underCap(genes []Gene, cfg MutationConfig) bool {
	return cfg.MaxGenes <= 0 || len(genes) < cfg.MaxGenes
}

// randomIntron returns a fresh non-coding gene with a small random payload and a
// random activation/suppressor flag.
func randomIntron(rng *rand.Rand) Gene {
	n := 1 + rng.Intn(4)
	p := make([]byte, n)
	for i := range p {
		p[i] = byte(rng.Intn(256))
	}
	var flags byte
	if rng.Float64() < 0.3 {
		flags |= GeneActivationFlag
	}
	if rng.Float64() < 0.2 {
		flags |= GeneCrossoverSuppress
	}
	return Gene{ID: IntronGeneID, Flags: flags, Payload: p}
}

// RandomGenome builds a fresh strand: one random gene per coding locus plus a few
// introns, so a founder carries the full gene set once (homozygous when paired
// with itself). Evolution then duplicates/deletes loci.
func RandomGenome(reg *TraitRegistry, version uint8, rng *rand.Rand) Genome {
	specs := reg.CodingGeneSpecs()
	genes := make([]Gene, 0, len(specs)+2)
	for _, s := range specs {
		p := make([]byte, s.PayloadLen)
		for i := range p {
			p[i] = byte(rng.Intn(256))
		}
		genes = append(genes, Gene{ID: s.ID, Payload: p})
	}
	introns := 1 + rng.Intn(3)
	for i := 0; i < introns; i++ {
		genes = append(genes, randomIntron(rng))
	}
	rng.Shuffle(len(genes), func(i, j int) { genes[i], genes[j] = genes[j], genes[i] })
	return FromGenes(version, genes)
}
