package genome

import (
	"math/rand"
	"testing"
)

func threeGeneStrand() Genome {
	return FromGenes(1, []Gene{
		{ID: 1, Payload: []byte{0x10}},
		{ID: 2, Payload: []byte{0x20}},
		{ID: 3, Payload: []byte{0x30}},
	})
}

func TestMutateDuplicationAddsGene(t *testing.T) {
	g := threeGeneStrand()
	cfg := MutationConfig{DupProb: 1.0, MaxGenes: 64}
	Mutate(&g, cfg, rand.New(rand.NewSource(1)))
	if got := g.GeneCount(); got != 4 {
		t.Fatalf("duplication should yield 4 genes, got %d", got)
	}
}

func TestMutateDeletionRemovesGene(t *testing.T) {
	g := threeGeneStrand()
	cfg := MutationConfig{DelProb: 1.0, MaxGenes: 64}
	Mutate(&g, cfg, rand.New(rand.NewSource(2)))
	if got := g.GeneCount(); got != 2 {
		t.Fatalf("deletion should yield 2 genes, got %d", got)
	}
}

func TestMutateRespectsMaxGenes(t *testing.T) {
	g := threeGeneStrand()
	cfg := MutationConfig{DupProb: 1.0, InsProb: 1.0, MaxGenes: 3}
	Mutate(&g, cfg, rand.New(rand.NewSource(3)))
	if got := g.GeneCount(); got > 3 {
		t.Fatalf("max_genes cap exceeded: %d", got)
	}
}

func TestCrossoverProducesValidVariableStrand(t *testing.T) {
	a := FromGenes(1, []Gene{{ID: 1, Payload: []byte{1}}, {ID: 2, Payload: []byte{2}}})
	b := FromGenes(1, []Gene{
		{ID: 1, Payload: []byte{9}}, {ID: 2, Payload: []byte{8}},
		{ID: 3, Payload: []byte{7}}, {ID: 4, Payload: []byte{6}},
	})
	rng := rand.New(rand.NewSource(7))
	for i := 0; i < 20; i++ {
		child := Crossover(&a, &b, DefaultCrossoverConfig(), rng)
		if _, err := Parse(child.Raw); err != nil {
			t.Fatalf("crossover produced invalid strand: %v", err)
		}
		n := child.GeneCount()
		if n < 2 || n > 6 {
			t.Fatalf("unexpected gamete gene count %d", n)
		}
	}
}

func TestRandomGenomeHasAllLoci(t *testing.T) {
	reg, err := NewTraitRegistry([]TraitDescriptor{
		{Name: "a", GeneID: 1, BitWidth: 8, MapFunc: "linear", Max: 1},
		{Name: "b", GeneID: 2, BitWidth: 8, MapFunc: "linear", Max: 1},
	})
	if err != nil {
		t.Fatalf("registry: %v", err)
	}
	g := RandomGenome(reg, 1, rand.New(rand.NewSource(5)))
	seen := map[uint16]bool{}
	for _, gn := range g.Genes() {
		seen[gn.ID] = true
	}
	if !seen[1] || !seen[2] {
		t.Fatalf("random genome missing a coding locus: %v", seen)
	}
}
