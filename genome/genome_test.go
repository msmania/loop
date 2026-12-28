package genome

import (
	"math"
	"math/rand/v2"
	"reflect"
	"strings"
	"testing"
)

func TestTranslation(t *testing.T) {
	effect := func(size, speed int) (e [Count]int) {
		e[Size], e[Speed] = size, speed
		return e
	}
	for name, tc := range map[string]struct {
		strand Strand
		want   []Gene
	}{
		"nothing before ATG or after a stop counts": {"AACAAC ATG AACACC TAA AACAAC",
			[]Gene{{3 + 3, 18, [][2]int{}, effect(1, 1)}}},
		"the third letter is silent": {"ATG AAAAACAAGAAT TGA", []Gene{{0, 18, [][2]int{}, effect(4, 0)}}},
		"the second letter sets the direction": {"ATG AAC AGC AGC ACC ATC ATC TAG",
			[]Gene{{0, 24, [][2]int{}, effect(-1, -1)}}},
		"an intron inside a codon, with a stop and a start in it": {"ATG AA GTAATAAATGCAG C AAC TAA",
			[]Gene{{0, 25, [][2]int{{5, 18}}, effect(2, 0)}}},
		"an intron without an end is translated": {"ATG AAC GTAAAC TAA",
			[]Gene{{0, 15, [][2]int{}, [Count]int{Size: 2, Aggression: -1}}}},
		"a gene without a stop goes to the end": {"ATG AAC AA", []Gene{{0, 8, [][2]int{}, effect(1, 0)}}},
		"two genes": {"ATG AAC TAA C ATG ACC TAA",
			[]Gene{{0, 9, [][2]int{}, effect(1, 0)}, {10, 19, [][2]int{}, effect(0, 1)}}},
	} {
		s := Strand(strings.ReplaceAll(string(tc.strand), " ", ""))
		if got := s.Genes(); !reflect.DeepEqual(got, tc.want) {
			t.Errorf("%s: %s\n got %v\nwant %v", name, s, got, tc.want)
		}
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
