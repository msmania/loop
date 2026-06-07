package lethal

import (
	"alife-engine/entity"
	"alife-engine/genome"
)

// Result summarizes the lethal/deleterious-gene evaluation for an entity.
type Result struct {
	// Lethal is true when a lethal genotype is expressed and the entity should
	// not survive (e.g. fails to develop / is stillborn).
	Lethal bool
	// LethalGenes lists the names of genes that triggered lethality.
	LethalGenes []string
	// FitnessPenalty is a cumulative [0,1) penalty from surviving deleterious
	// genes, applied to reproduction/energy by the caller.
	FitnessPenalty float64
	// DeleteriousGenes lists names of expressed sub-lethal harmful genes.
	DeleteriousGenes []string
}

// severityPenalty maps a severity label to a fitness penalty contribution.
func severityPenalty(sev string) float64 {
	switch sev {
	case "mild":
		return 0.05
	case "moderate":
		return 0.15
	case "lethal":
		return 1.0
	default:
		return 0
	}
}

// Check evaluates all deleterious/lethal descriptors against an entity's diploid
// genome. An allele is "active" in a strand when at least one copy of the locus
// is expressed there.
func Check(reg *genome.TraitRegistry, e *entity.Entity) Result {
	var res Result
	genesA := e.GenomeA.Genes()
	genesB := e.GenomeB.Genes()
	for _, d := range reg.All() {
		if d.Severity == "" && d.DominanceType == "" {
			continue // not a deleterious gene
		}
		dd := d // local copy for &
		a := dd.AlleleActive(genesA)
		b := dd.AlleleActive(genesB)

		switch d.DominanceType {
		case "dominant_lethal":
			if a || b {
				res.Lethal = true
				res.LethalGenes = append(res.LethalGenes, d.Name)
				continue
			}
		case "recessive_lethal":
			if a && b {
				res.Lethal = true
				res.LethalGenes = append(res.LethalGenes, d.Name)
				continue
			}
			// A single recessive-lethal allele is a carrier: mild penalty only.
			if a != b {
				res.FitnessPenalty += severityPenalty("mild")
				res.DeleteriousGenes = append(res.DeleteriousGenes, d.Name+"(carrier)")
			}
			continue
		}

		// Non-lethal deleterious genes contribute a graded penalty when expressed.
		if d.Severity != "" && d.Severity != "lethal" {
			expressed := false
			switch d.Dominance {
			case "recessive":
				expressed = a && b
			default: // dominant / codominant / additive: any allele expresses
				expressed = a || b
			}
			if expressed {
				res.FitnessPenalty += severityPenalty(d.Severity)
				res.DeleteriousGenes = append(res.DeleteriousGenes, d.Name)
			}
		}
	}
	if res.FitnessPenalty > 0.95 {
		res.FitnessPenalty = 0.95
	}
	return res
}
