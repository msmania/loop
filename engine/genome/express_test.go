package genome

import (
	"math"
	"testing"
)

func sizeReg(t *testing.T, dominance string) *TraitRegistry {
	t.Helper()
	reg, err := NewTraitRegistry([]TraitDescriptor{{
		Name: "size", GeneID: 1, BitWidth: 8,
		MapFunc: "linear", Min: 0.1, Max: 1.0, Dominance: dominance,
	}})
	if err != nil {
		t.Fatalf("registry: %v", err)
	}
	return reg
}

func sizeGene(b byte) Gene { return Gene{ID: 1, Payload: []byte{b}} }

func strand(genes ...Gene) Genome { return FromGenes(1, genes) }

func TestAdditiveSumsAcrossAlleles(t *testing.T) {
	reg := sizeReg(t, "additive")
	// raw 0x20 -> norm .125 -> 0.1 + .125*0.9 = 0.2125 per copy.
	a := strand(sizeGene(0x20))
	got := reg.Express(&a, &a)["size"].Raw // homozygous: 0.2129 + 0.2129
	if math.Abs(got-0.4259) > 1e-3 {
		t.Fatalf("additive homozygous size = %v, want ~0.426 (sum of alleles)", got)
	}
}

func TestCopyNumberIncreasesExpression(t *testing.T) {
	reg := sizeReg(t, "additive")
	one := strand(sizeGene(0x20))
	two := strand(sizeGene(0x20), sizeGene(0x20)) // duplicated locus (CNV)
	v1 := reg.Express(&one, &one)["size"].Raw
	v2 := reg.Express(&two, &two)["size"].Raw
	if !(v2 > v1) {
		t.Fatalf("two copies (%v) should express more than one (%v)", v2, v1)
	}
}

func TestAdditiveClampsAtMax(t *testing.T) {
	reg := sizeReg(t, "additive")
	a := strand(sizeGene(0xFF)) // ~1.0 each allele; sum clamps to Max 1.0
	got := reg.Express(&a, &a)["size"].Raw
	if math.Abs(got-1.0) > 1e-9 {
		t.Fatalf("additive size = %v, want clamped 1.0", got)
	}
}

func TestDeletedLocusFallsBack(t *testing.T) {
	reg := sizeReg(t, "additive")
	empty := strand()                              // no size gene at all
	got := reg.Express(&empty, &empty)["size"].Raw // decode(0)=0.1 per allele, sum 0.2
	if math.Abs(got-0.2) > 1e-6 {
		t.Fatalf("missing locus size = %v, want ~0.2 (fallback raw 0)", got)
	}
}

func TestExtractBitsMSBFirst(t *testing.T) {
	if got := ExtractBits([]byte{0b10110000}, 0, 0, 4); got != 0b1011 {
		t.Fatalf("ExtractBits = %b, want 1011", got)
	}
}

func TestGeneRoundTrip(t *testing.T) {
	g := FromGenes(1, []Gene{
		{ID: 1, Payload: []byte{0xAB}},
		{ID: 0, Flags: GeneActivationFlag, Payload: []byte{1, 2, 3}},
		{ID: 9, Payload: []byte{0xC0}},
	})
	genes := g.Genes()
	if len(genes) != 3 {
		t.Fatalf("got %d genes, want 3", len(genes))
	}
	if genes[0].ID != 1 || genes[0].Payload[0] != 0xAB {
		t.Fatalf("gene 0 mismatch: %+v", genes[0])
	}
	if !genes[1].IsIntron() || !genes[1].Activated() {
		t.Fatalf("gene 1 should be an activated intron: %+v", genes[1])
	}
}
