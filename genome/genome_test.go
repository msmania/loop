package genome

import (
	"math"
	"math/rand/v2"
	"reflect"
	"strings"
	"testing"
)

func TestTranslation(t *testing.T) {
	for name, tc := range map[string]struct {
		strand Strand
		want   []Gene
	}{
		"nothing before ATG or after a stop counts": {"AACAAC ATG AAA GAT TAA AACAAC", []Gene{{6, 18, [][2]int{}, "MKD"}}},
		"the third letter is often silent":          {"ATG CTA CTC CTG CTT TGG TGA", []Gene{{0, 21, [][2]int{}, "MLLLLW"}}},
		"an intron inside a codon, with a stop and a start in it": {"ATG AA GTAATAAATGCAG C TTT TAA",
			[]Gene{{0, 25, [][2]int{{5, 18}}, "MNF"}}},
		"an intron cannot start in the start codon": {"ATG TAA CAG", []Gene{{0, 6, [][2]int{}, "M"}}},
		"an intron without an end is translated":    {"ATG AAC GTAAAC TAA", []Gene{{0, 15, [][2]int{}, "MNVN"}}},
		"a gene without a stop goes to the end":     {"ATG AAC AA", []Gene{{0, 8, [][2]int{}, "MN"}}},
		"two genes":                                 {"ATG AAC TAG C ATG ACC TAA", []Gene{{0, 9, [][2]int{}, "MN"}, {10, 19, [][2]int{}, "MT"}}},
	} {
		s := Strand(strings.ReplaceAll(string(tc.strand), " ", ""))
		if got := s.Genes(); !reflect.DeepEqual(got, tc.want) {
			t.Errorf("%s: %s\n got %v\nwant %v", name, s, got, tc.want)
		}
	}
}

// Whatever the chain, its amino acids are in different cells, each beside the
// one before, and a fold does not depend on what was folded earlier.
func TestFold(t *testing.T) {
	rng := rand.New(rand.NewPCG(1, 0))
	proteins := []Protein{"", "M", Protein(strings.Repeat("R", MaxLen/3)), Protein(strings.Repeat("I", MaxLen/3))}
	for range 500 {
		p := make([]byte, 1+rng.IntN(80))
		for i := range p {
			p[i] = aminoAcids[rng.IntN(20)]
		}
		proteins = append(proteins, Protein(p))
	}
	stable := 0
	var first []Fold
	for _, p := range proteins {
		f := p.Fold()
		first = append(first, f)
		used := map[[2]int]bool{}
		for i, c := range f.Cells {
			if used[c] {
				t.Fatalf("%s: two amino acids at %v", p, c)
			}
			used[c] = true
			if i > 0 {
				x, y := c[0]-f.Cells[i-1][0], c[1]-f.Cells[i-1][1]
				if x*x+y*y != 1 {
					t.Fatalf("%s: a gap in the chain before %d", p, i)
				}
			}
		}
		if f.Stability > 0 && (len(f.Cells) != len(p) || used[f.Pocket]) {
			t.Fatalf("%s: stable, but unfinished or with a filled pocket: %+v", p, f)
		}
		if f.Stability > 0.5 {
			stable++
		}
	}
	if stable < 10 || stable > len(proteins)/2 {
		t.Errorf("%d of %d folds are stable", stable, len(proteins))
	}
	for i := len(proteins) - 1; i >= 0; i-- {
		if got := proteins[i].Fold(); !reflect.DeepEqual(got, first[i]) {
			t.Fatalf("%s folds differently the second time", proteins[i])
		}
	}
}

// The point of folding: the stronger a protein, the rarer the mutations that
// make it stronger. A chain of one amino acid, which folds best, is no shortcut.
func TestStrongProteinsAreHardToImprove(t *testing.T) {
	for _, a := range aminoAcids {
		for i, v := range Protein(strings.Repeat(string(a), 30)).Fold().Effect {
			if math.Abs(v) > 1e-9 {
				t.Errorf("30 times %c changes %s by %v", a, Table[i].Name, v)
			}
		}
	}
	rng := rand.New(rand.NewPCG(1, 0))
	var better, worse, tries [2]float64 // weak and strong ones
	for range 12 {
		p := []byte(strings.Repeat("M", 30))
		for i := range p {
			p[i] = aminoAcids[rng.IntN(20)]
		}
		now := Protein(p).Fold().Effect[Digestion]
		for range 1500 {
			q := []byte(string(p))
			q[rng.IntN(len(q))] = aminoAcids[rng.IntN(20)]
			v := Protein(q).Fold().Effect[Digestion]
			if now > 1 {
				k := 0
				if now > 7 {
					k = 1
				}
				tries[k]++
				if v > now+1e-9 {
					better[k]++
				} else if v < now-1e-9 {
					worse[k]++
				}
			}
			if v >= now {
				p, now = q, v
			}
		}
	}
	t.Logf("better %.4f %.4f, worse %.3f %.3f of %v", better[0]/tries[0], better[1]/tries[1], worse[0]/tries[0], worse[1]/tries[1], tries)
	if better[1]/tries[1] > better[0]/tries[0]/2 || worse[1]/tries[1] < 0.5 {
		t.Error("strong proteins are as easy to improve as weak ones")
	}
}

// Strands that differ by a few added or lost letters must still line up.
// Otherwise children lose or double whatever is after the crossover.
func TestCrossoverLinesUpShiftedStrands(t *testing.T) {
	rng := rand.New(rand.NewPCG(1, 0))
	a := string(randomLetters(rng, 600))
	g := Genome{Strand(a), Strand(a[:100] + "ACGTACGTAC" + a[100:400] + a[405:])}
	shapes := map[int]bool{}
	for range 500 {
		s := g.Gamete(rng, false)
		if len(s) != 600 && len(s) != 610 && len(s) != 595 && len(s) != 605 {
			t.Fatalf("a gamete has %d letters", len(s))
		}
		shapes[len(s)] = true
	}
	if len(shapes) != 4 {
		t.Errorf("not every combination of the two differences came up: %v", shapes)
	}
}

// Recombination alone must not make genomes shorter or longer on average. It
// did at first, and after 300 generations little was left of them.
func TestRecombinationKeepsTheMeanLength(t *testing.T) {
	for name, other := range map[string]func(a string, rng *rand.Rand) string{
		"unrelated":    func(_ string, rng *rand.Rand) string { return string(randomLetters(rng, 500)) },
		"part lost":    func(a string, rng *rand.Rand) string { return a[:300] + a[400:] },
		"part doubled": func(a string, rng *rand.Rand) string { return a[:400] + a[300:] },
		"end lost":     func(a string, rng *rand.Rand) string { return a[:500] },
	} {
		t.Run(name, func(t *testing.T) {
			t.Parallel()
			rng := rand.New(rand.NewPCG(1, 0))
			const n = 40000
			sum := 0.0
			var g Genome
			for i := range n {
				if i%100 == 0 {
					a := string(randomLetters(rng, 600))
					g = Genome{Strand(a), Strand(other(a, rng))}
				}
				sum += float64(len(g.recombine(rng))) - float64(len(g[0])+len(g[1]))/2
			}
			// The lengths differ by 100, so the mean of n has a deviation of 50/sqrt(n).
			if mean := sum / n; math.Abs(mean) > 4*50/math.Sqrt(n) {
				t.Errorf("gametes are %+.2f letters longer than the strands", mean)
			}
		})
	}
}

func TestMutationKeepsGenomesValid(t *testing.T) {
	rng := rand.New(rand.NewPCG(1, 0))
	g := Random(rng)
	for range 5000 {
		g = Genome{g.Gamete(rng, true), g.Gamete(rng, true)}
		if g[0] == "" && g[1] == "" {
			g = Random(rng)
		}
		if got, err := Parse(g.String()); err != nil || got != g {
			t.Fatalf("Parse(%q) = %q, %v", g, got, err)
		}
		for i, v := range g.Traits() {
			if math.IsNaN(v) || v < Table[i].Min || v > Table[i].Max {
				t.Fatalf("%s is %f", Table[i].Name, v)
			}
		}
	}
}

func TestParseRejects(t *testing.T) {
	for _, bad := range []string{"", "dcf7bf91796d7f5c", "ACGU", "A/C/G", "AC GT", strings.Repeat("A", MaxLen+1)} {
		if _, err := Parse(bad); err == nil {
			t.Errorf("Parse(%q) should fail", bad)
		}
	}
	if g, err := Parse(" acgt\n"); err != nil || g != (Genome{"ACGT", "ACGT"}) {
		t.Errorf("got %v, %v", g, err)
	}
}
