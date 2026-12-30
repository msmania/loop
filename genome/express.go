package genome

import (
	"math"
	"strings"
)

// The traits. Ranges are the same in every field, so that a genome means the
// same thing wherever it lives.
const (
	// Body. Each of these costs energy.
	Size = iota
	Speed
	Vision
	// Efficiency. More is better everywhere, but an entity without a good gene
	// for it has little.
	Digestion
	Metabolism
	// Behaviour. Weights that decide what an entity does next.
	FoodPull
	MatePull
	Aggression
	Fear
	MateEnergy

	Count
)

// Info describes a trait.
type Info struct {
	Name string  `json:"name"`
	Min  float64 `json:"min"`
	Max  float64 `json:"max"`
	Help string  `json:"help"`

	middle float64 // what the genes must add up to for the middle of the range
}

// Table lists all traits, indexed by the constants above.
var Table = [Count]Info{
	Size:       {"size", 0.5, 2, "wins fights and stores more energy", 0},
	Speed:      {"speed", 0.2, 2, "distance per tick", 0},
	Vision:     {"vision", 2, 20, "how far it can see", 0},
	Digestion:  {"digestion", 0.9, 2, "multiplies the energy it gets from food", 8},
	Metabolism: {"metabolism", 0.9, 2, "divides the energy it needs at rest", 8},
	FoodPull:   {"food pull", 0, 1, "urge to go to food when hungry", 0},
	MatePull:   {"mate pull", 0, 1, "urge to go to a mate when ready", 0},
	Aggression: {"aggression", 0, 1, "urge to hunt smaller entities when hungry", 0},
	Fear:       {"fear", 0, 1, "urge to flee from larger entities", 0},
	MateEnergy: {"mate energy", 0.3, 0.95, "how full it must be before it mates", 0},
}

// Traits are the values of every trait of one entity.
type Traits [Count]float64

// Signals in a strand. Everything between the end of one gene and the start
// of the next is ignored, and so is an intron within a gene.
const (
	start       = "ATG"
	intronStart = "GTAA"
	intronEnd   = "CAG"
)

// steepness is how much an effect of 1 pushes a trait.
const steepness = 0.3

// code is the standard genetic code, for codons in the order AAA, AAC, AAG,
// AAT, ACA and so on. A star is a stop.
const code = "KNKNTTTTRSRSIIMIQHQHPPPPRRRRLLLLEDEDAAAAGGGGVVVV*Y*YSSSS*CWCLFLF"

// Gene is a stretch of a strand that is translated.
type Gene struct {
	Start   int      `json:"start"`
	End     int      `json:"end"`     // position after its last letter
	Introns [][2]int `json:"introns"` // start and end of the parts that are cut out
	Protein Protein  `json:"protein"`
}

// Genes reads a strand from left to right. A gene goes from ATG to the next
// stop codon (TAA, TAG or TGA) in its frame, or to the end of the strand.
func (s Strand) Genes() []Gene {
	var genes []Gene
	for at := 0; ; {
		i := strings.Index(string(s[at:]), start)
		if i < 0 {
			return genes
		}
		g := s.translate(at + i)
		genes = append(genes, g)
		at = g.End
	}
}

// translate reads the gene that starts at a position. Introns are cut out
// first, so one can sit inside a codon.
func (s Strand) translate(from int) Gene {
	g := Gene{Start: from, End: len(s), Introns: [][2]int{}}
	var protein []byte
	codon, n := 0, 0
	for i := from; i < len(s); i++ {
		if rest := string(s[i:]); i >= from+len(start) && strings.HasPrefix(rest, intronStart) {
			if end := strings.Index(rest[len(intronStart):], intronEnd); end >= 0 {
				end += i + len(intronStart) + len(intronEnd)
				g.Introns = append(g.Introns, [2]int{i, end})
				i = end - 1
				continue
			}
		}
		codon = codon*4 + strings.IndexByte(letters, s[i])
		if n++; n < 3 {
			continue
		}
		if code[codon] == '*' {
			g.End = i + 1
			break
		}
		protein = append(protein, code[codon])
		codon, n = 0, 0
	}
	g.Protein = Protein(protein)
	return g
}

// Traits translates the genome. The effects of all proteins of both strands add
// up, and the sum is squeezed into the trait's range.
func (g Genome) Traits() Traits {
	var sum [Count]float64
	for _, s := range g {
		for _, gene := range s.Genes() {
			for i, v := range gene.Protein.Fold().Effect {
				sum[i] += v
			}
		}
	}
	var t Traits
	for i, info := range Table {
		t[i] = info.Min + (info.Max-info.Min)/(1+math.Exp(-steepness*(sum[i]-info.middle)))
	}
	return t
}

// Mean returns the average of ts, and the index of the one most like it.
func Mean(ts []Traits) (mean Traits, typical int) {
	for _, t := range ts {
		for i, v := range t {
			mean[i] += v / float64(len(ts))
		}
	}
	best := math.Inf(1)
	for n, t := range ts {
		distance := 0.0
		for i, info := range Table {
			d := (t[i] - mean[i]) / (info.Max - info.Min)
			distance += d * d
		}
		if distance < best {
			best, typical = distance, n
		}
	}
	return mean, typical
}
