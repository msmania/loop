// Package wire defines the byte and JSON contracts the engine shares with the
// API/frontend: the genome encoding used on Redis commands and the message
// shapes published on the world channels. It is the single source of truth for
// the protocol; the Python side mirrors these structures in schemas/ws.py and
// services/genome_service.py.
package wire

import (
	"encoding/base64"
	"fmt"

	"alife-engine/genome"
)

// DecodeStrand decodes and validates a base64-encoded variable-length strand.
func DecodeStrand(b64 string) (genome.Genome, error) {
	raw, err := base64.StdEncoding.DecodeString(b64)
	if err != nil {
		return genome.Genome{}, fmt.Errorf("genome base64: %w", err)
	}
	return genome.Parse(raw)
}

// EncodeStrand base64-encodes a strand's bytes.
func EncodeStrand(g *genome.Genome) string {
	return base64.StdEncoding.EncodeToString(g.Raw)
}

// DecodeDiploid decodes a base64 haploid template into a homozygous diploid pair
// (both alleles equal). Spawn pools always carry a single designed strand;
// founders are homozygous, and heterozygosity emerges through breeding.
func DecodeDiploid(b64 string) (a, b genome.Genome, err error) {
	g, err := DecodeStrand(b64)
	if err != nil {
		return a, b, err
	}
	return g, g.Clone(), nil
}
