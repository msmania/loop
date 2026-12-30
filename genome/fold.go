package genome

import (
	"math"
	"strings"
	"sync"
)

// A protein folds on a square grid. Its amino acids are placed one after the
// other, each next to the one before, where it sticks best to those already
// there. What the protein does is read from its pocket: the empty cell with the
// most amino acids around it.

// Protein is a chain of amino acids, one letter each, as in aminoAcids.
type Protein string

// Fold is the shape of a protein and what it does.
type Fold struct {
	Cells     [][2]int       `json:"cells"`     // column and row of each amino acid; fewer if the chain got stuck
	Pocket    [2]int         `json:"pocket"`    // without a meaning if Stability is 0
	Stability float64        `json:"stability"` // 0 to 1; how much of its effect the protein has
	Effect    [Count]float64 `json:"effect"`    // how much it pushes each trait up or down
}

const (
	aminoAcids = "ARNDCQEGHILKMFPSTWYV"

	lookAhead = 4 // amino acids whose best places are tried before the first is fixed

	// Energy of two amino acids side by side, in hundredths. Less is better.
	touching  = -10
	waterTerm = -225 // times how much each one avoids water, 0 to 1
	charges   = 100  // times both charges, so opposite ones attract

	// Energy per amino acid at which a fold is half stable, and how sharply
	// stability changes around it.
	halfStable     = -0.45
	stabilitySlope = 8
)

// Measured properties of the amino acids, in the order of aminoAcids.
var (
	// Kyte and Doolittle, 1982. Above 0 avoids water.
	hydropathy = [20]float64{1.8, -4.5, -3.5, -3.5, 2.5, -3.5, -3.5, -0.4, -3.2, 4.5, 3.8, -3.9, 1.9, 2.8, -1.6, -0.8, -0.7, -0.9, -1.3, 4.2}
	// Cubic angstroms. Zamyatnin, 1972.
	volume = [20]float64{88.6, 173.4, 114.1, 111.1, 108.5, 143.8, 138.4, 60.1, 153.2, 166.7, 166.7, 168.6, 162.9, 189.9, 112.7, 89.0, 116.1, 227.8, 193.6, 140.0}
	// How often it is found in helices and in sheets. Chou and Fasman, 1978.
	helix = [20]float64{1.42, 0.98, 0.67, 1.01, 0.70, 1.11, 1.51, 0.57, 1.00, 1.08, 1.21, 1.16, 1.45, 1.13, 0.57, 0.77, 0.83, 1.08, 0.69, 1.06}
	sheet = [20]float64{0.83, 0.93, 0.89, 0.54, 1.19, 1.10, 0.37, 0.75, 0.87, 1.60, 1.30, 0.74, 1.05, 1.38, 0.55, 0.75, 1.19, 1.37, 1.47, 1.70}
	// At the acidity of a cell.
	charge = [20]float64{1: 1, 3: -1, 6: -1, 11: 1}
)

// properties says which traits a property of the amino acids around the pocket
// pushes: one with their sum, the other with the difference of the two sides.
var properties = [Count / 2]struct {
	of          [20]float64 // mean 0 and deviation 1 over the 20
	sum, across int
}{
	{standard(volume), Size, FoodPull},
	{standard(hydropathy), Speed, Fear},
	{standard(sheet), Vision, MatePull},
	{standard(charge), Digestion, Aggression},
	{standard(helix), Metabolism, MateEnergy},
}

func standard(v [20]float64) [20]float64 {
	var mean, variance float64
	for _, x := range v {
		mean += x / 20
	}
	for _, x := range v {
		variance += (x - mean) * (x - mean) / 20
	}
	for i := range v {
		v[i] = (v[i] - mean) / math.Sqrt(variance)
	}
	return v
}

// contact is the energy of two amino acids side by side.
var contact = func() (e [20][20]int) {
	for i := range e {
		for j := range e {
			water := max(hydropathy[i], 0) * max(hydropathy[j], 0) / (4.5 * 4.5)
			e[i][j] = touching + int(math.Round(waterTerm*water+charges*charge[i]*charge[j]))
		}
	}
	return e
}()

// The grid is a slice of rows, large enough for the longest chain in a line.
const side = 2*(MaxLen/3) + 5

var (
	beside = [4]int{1, side, -side, -1}
	// The first half is above or to the left, the second below or to the right.
	around = [8]int{-side - 1, -side, -side + 1, -1, 1, side - 1, side, side + 1}
)

// folder has the state of one fold in progress. A cell holds the number of the
// amino acid in it, from 1, or 0.
type folder struct {
	grid  [side * side]int16
	chain []int // index in aminoAcids
}

var folders = sync.Pool{New: func() any { return new(folder) }}

// Fold computes the shape and the effect of a protein.
func (p Protein) Fold() Fold {
	f := folders.Get().(*folder)
	defer folders.Put(f)
	f.chain = f.chain[:0]
	for i := range len(p) {
		f.chain = append(f.chain, strings.IndexByte(aminoAcids, p[i]))
	}

	const start = side*(side/2) + side/2
	at, energy := start, 0
	var cells []int
	for i := range f.chain {
		if i > 0 {
			_, step := f.best(i, at, lookAhead)
			if step == 0 {
				break // no free cell left beside it
			}
			at += step
			energy += f.touch(i, at)
		}
		f.grid[at] = int16(i + 1)
		cells = append(cells, at)
	}

	xy := func(cell int) [2]int { return [2]int{cell%side - side/2, cell/side - side/2} }
	out := Fold{Cells: make([][2]int, len(cells))}
	for i, c := range cells {
		out.Cells[i] = xy(c)
	}
	if len(cells) == len(f.chain) && len(cells) > 0 {
		perLink := float64(energy) / 100 / float64(len(cells))
		out.Stability = 1 / (1 + math.Exp(stabilitySlope*(perLink-halfStable)))
		pocket := f.pocket(cells)
		out.Pocket = xy(pocket)
		out.Effect = f.effect(pocket, out.Stability)
	}
	for _, c := range cells {
		f.grid[c] = 0
	}
	return out
}

// touch is the energy amino acid i has at a cell. The one before it is always
// beside it and does not count.
func (f *folder) touch(i, cell int) (energy int) {
	for _, d := range beside {
		if j := int(f.grid[cell+d]) - 1; j >= 0 && j < i-1 {
			energy += contact[f.chain[i]][f.chain[j]]
		}
	}
	return energy
}

// best finds the least energy that amino acid i and the next ones can have, and
// the first step to get there. The step is 0 if there is no way on.
func (f *folder) best(i, at, depth int) (energy, step int) {
	if depth == 0 || i == len(f.chain) {
		return 0, 0
	}
	energy = math.MaxInt
	for _, d := range beside {
		cell := at + d
		if f.grid[cell] != 0 {
			continue
		}
		e := f.touch(i, cell)
		f.grid[cell] = int16(i + 1)
		rest, next := f.best(i+1, cell, depth-1)
		f.grid[cell] = 0
		if next == 0 && depth > 1 && i+1 < len(f.chain) {
			rest = 1 << 20 // a dead end, only if there is nothing else
		}
		if e+rest < energy {
			energy, step = e+rest, d
		}
	}
	return energy, step
}

// pocket finds the empty cell with the most amino acids around it. The first
// one along the chain wins a tie.
func (f *folder) pocket(cells []int) int {
	best, most := 0, 0
	for _, c := range cells {
		for _, d := range around {
			if f.grid[c+d] != 0 {
				continue
			}
			n := 0
			for _, d2 := range around {
				if f.grid[c+d+d2] != 0 {
					n++
				}
			}
			if n > most {
				best, most = c+d, n
			}
		}
	}
	return best
}

// effect reads the amino acids around the pocket. Each counts by how it differs
// from the average of the whole chain, so a chain of all the same does nothing.
func (f *folder) effect(pocket int, stability float64) (e [Count]float64) {
	for _, p := range properties {
		mean := 0.0
		for _, a := range f.chain {
			mean += p.of[a] / float64(len(f.chain))
		}
		for n, d := range around {
			i := int(f.grid[pocket+d]) - 1
			if i < 0 {
				continue
			}
			v := (p.of[f.chain[i]] - mean) * stability
			e[p.sum] += v
			if n < len(around)/2 {
				v = -v
			}
			e[p.across] += v
		}
	}
	return e
}
