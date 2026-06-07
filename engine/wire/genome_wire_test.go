package wire

import (
	"encoding/base64"
	"testing"

	"alife-engine/genome"
)

func sampleStrand() genome.Genome {
	return genome.FromGenes(1, []genome.Gene{
		{ID: 1, Payload: []byte{0x42}},
		{ID: 0, Payload: []byte{1, 2}},
		{ID: 9, Payload: []byte{0xC0}},
	})
}

func TestStrandRoundTrip(t *testing.T) {
	g := sampleStrand()
	got, err := DecodeStrand(EncodeStrand(&g))
	if err != nil {
		t.Fatalf("decode: %v", err)
	}
	if string(got.Raw) != string(g.Raw) {
		t.Fatalf("round trip mismatch")
	}
}

func TestDecodeDiploidHomozygous(t *testing.T) {
	g := sampleStrand()
	a, b, err := DecodeDiploid(EncodeStrand(&g))
	if err != nil {
		t.Fatalf("decode: %v", err)
	}
	if string(a.Raw) != string(g.Raw) || string(b.Raw) != string(g.Raw) {
		t.Fatalf("haploid template must duplicate into both homozygous alleles")
	}
	// Mutating one allele must not affect the other (independent backing).
	a.Raw[0] ^= 0xFF
	if string(b.Raw) == string(a.Raw) {
		t.Fatalf("diploid alleles must not share a backing array")
	}
}

func TestDecodeStrandRejectsTruncated(t *testing.T) {
	// A header claiming a gene whose payload runs past the end.
	bad := base64.StdEncoding.EncodeToString([]byte{1, 0, 0, 1, 0, 1, 0, 5, 0xAA})
	if _, err := DecodeStrand(bad); err == nil {
		t.Fatalf("expected error for truncated gene")
	}
}
