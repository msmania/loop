package genome

import (
	"math/rand/v2"
	"testing"
)

func TestGameteTakesEachGeneFromAParentStrand(t *testing.T) {
	rng := rand.New(rand.NewPCG(1, 0))
	mixed := false
	for range 200 {
		g := Random(rng)
		s := g.Gamete(rng, false)
		for i := range s {
			if s[i] != g[0][i] && s[i] != g[1][i] {
				t.Fatalf("gene %d is %d, not from %v", i, s[i], g)
			}
		}
		mixed = mixed || (s != g[0] && s != g[1])
	}
	if !mixed {
		t.Error("strands were never recombined")
	}
}

func TestParseReadsString(t *testing.T) {
	rng := rand.New(rand.NewPCG(1, 0))
	diploid := Random(rng)
	for _, g := range []Genome{diploid, {diploid[0], diploid[0]}} {
		if got, err := Parse(g.String()); err != nil || got != g {
			t.Errorf("Parse(%q) = %v, %v", g, got, err)
		}
	}
	for _, bad := range []string{"", "zz", "00", g17()} {
		if _, err := Parse(bad); err == nil {
			t.Errorf("Parse(%q) should fail", bad)
		}
	}
}

func g17() string { return "0000000000000000" + "00" }
