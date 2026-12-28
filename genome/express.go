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
}

// Table lists all traits, indexed by the constants above.
var Table = [Count]Info{
	Size:       {"size", 0.5, 2, "wins fights and stores more energy"},
	Speed:      {"speed", 0.2, 2, "distance per tick"},
	Vision:     {"vision", 2, 20, "how far it can see"},
	FoodPull:   {"food pull", 0, 1, "urge to go to food when hungry"},
	MatePull:   {"mate pull", 0, 1, "urge to go to a mate when ready"},
	Aggression: {"aggression", 0, 1, "urge to hunt smaller entities when hungry"},
	Fear:       {"fear", 0, 1, "urge to flee from larger entities"},
	MateEnergy: {"mate energy", 0.3, 0.95, "how full it must be before it mates"},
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

// steepness is how much one step pushes a trait. Two random strands get
// anywhere between about 5% and 95% of a trait's range.
const steepness = 0.3

// Gene is a stretch of a strand that is translated.
type Gene struct {
	Start   int        `json:"start"`
	End     int        `json:"end"`     // position after its last letter
	Introns [][2]int   `json:"introns"` // start and end of the parts that are cut out
	Effect  [Count]int `json:"effect"`  // steps it pushes each trait up or down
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
	var codon [3]byte
	n := 0
	for i := from + len(start); i < len(s); i++ {
		if rest := string(s[i:]); strings.HasPrefix(rest, intronStart) {
			if end := strings.Index(rest[len(intronStart):], intronEnd); end >= 0 {
				end += i + len(intronStart) + len(intronEnd)
				g.Introns = append(g.Introns, [2]int{i, end})
				i = end - 1
				continue
			}
		}
		codon[n] = s[i]
		if n++; n < 3 {
			continue
		}
		n = 0
		switch string(codon[:]) {
		case "TAA", "TAG", "TGA":
			g.End = i + 1
			return g
		}
		trait, step := meaning(codon)
		g.Effect[trait] += step
	}
	return g
}

// meaning is the genetic code. The first letter and whether the second is one
// of A and G or of C and T choose the trait. The second letter also chooses
// the direction. The third has no meaning, except in a stop codon.
func meaning(codon [3]byte) (trait, step int) {
	trait = 2 * strings.IndexByte(letters, codon[0])
	switch codon[1] {
	case 'A':
		return trait, 1
	case 'G':
		return trait, -1
	case 'C':
		return trait + 1, 1
	default:
		return trait + 1, -1
	}
}

// Traits translates the genome. All genes of both strands add up, and the sum
// is squeezed into the trait's range. A trait no gene affects is in the middle.
func (g Genome) Traits() Traits {
	var sum [Count]int
	for _, s := range g {
		for _, gene := range s.Genes() {
			for i, v := range gene.Effect {
				sum[i] += v
			}
		}
	}
	var t Traits
	for i, info := range Table {
		t[i] = info.Min + (info.Max-info.Min)/(1+math.Exp(-steepness*float64(sum[i])))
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
