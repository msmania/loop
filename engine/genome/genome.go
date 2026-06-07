package genome

import (
	"encoding/binary"
	"fmt"
)

// Genome is a variable-length, tag-based diploid strand. Each entity carries two
// strands (GenomeA, GenomeB), which may differ in length and gene content.
//
// Strand layout:
//
//	header: [0] version  [1] flags(reserved)  [2..3] gene_count (uint16 BE)
//	gene  : [0..1] gene_id (uint16 BE; 0 = intron/non-coding)
//	        [2]   flags (bit7 activation, bit6 crossover-suppress; rest reserved)
//	        [3]   payload_len
//	        [4..] payload
//
// Genes are located by gene_id, not by position, so they can be duplicated,
// deleted, and reordered freely (copy-number variation / evolvable length).
const (
	HeaderSize     = 4
	GeneHeaderSize = 4 // id(2) + flags(1) + payload_len(1)
	IntronGeneID   = 0 // reserved id for non-coding genes
	MaxPayloadLen  = 255
)

// Gene flag bit masks (the gene's flags byte).
const (
	GeneActivationFlag    = 0x80 // bit 7: intron may adopt a coding id via mutation
	GeneCrossoverSuppress = 0x40 // bit 6: lowers recombination probability at this gene
)

// Genome is a variable-length strand.
type Genome struct {
	Raw []byte
}

// Gene is a parsed view of one gene. Payload aliases the genome's backing array
// (use cloneGene before mutating in a context that must not affect the source).
type Gene struct {
	ID      uint16
	Flags   byte
	Payload []byte
}

// IsIntron reports whether the gene is non-coding.
func (gn Gene) IsIntron() bool { return gn.ID == IntronGeneID }

// Activated reports whether the gene's activation flag is set.
func (gn Gene) Activated() bool { return gn.Flags&GeneActivationFlag != 0 }

// SuppressesCrossover reports whether the gene lowers recombination locally.
func (gn Gene) SuppressesCrossover() bool { return gn.Flags&GeneCrossoverSuppress != 0 }

func cloneGene(gn Gene) Gene {
	p := make([]byte, len(gn.Payload))
	copy(p, gn.Payload)
	return Gene{ID: gn.ID, Flags: gn.Flags, Payload: p}
}

// Version reports the header version byte (0 for an empty/short strand).
func (g *Genome) Version() uint8 {
	if len(g.Raw) < 1 {
		return 0
	}
	return g.Raw[0]
}

// Genes parses and returns the strand's genes. Payload slices alias g.Raw.
// Parsing stops at the first truncated gene, tolerating a malformed tail.
func (g *Genome) Genes() []Gene {
	genes := make([]Gene, 0, 8)
	if len(g.Raw) < HeaderSize {
		return genes
	}
	pos := HeaderSize
	for pos+GeneHeaderSize <= len(g.Raw) {
		id := binary.BigEndian.Uint16(g.Raw[pos : pos+2])
		flags := g.Raw[pos+2]
		plen := int(g.Raw[pos+3])
		start := pos + GeneHeaderSize
		if start+plen > len(g.Raw) {
			break
		}
		genes = append(genes, Gene{ID: id, Flags: flags, Payload: g.Raw[start : start+plen]})
		pos = start + plen
	}
	return genes
}

// GenesCopy returns deep copies of the genes (independent payloads), suitable
// for structural editing before re-serializing.
func (g *Genome) GenesCopy() []Gene {
	src := g.Genes()
	out := make([]Gene, len(src))
	for i, gn := range src {
		out[i] = cloneGene(gn)
	}
	return out
}

// GeneCount reports the number of parseable genes.
func (g *Genome) GeneCount() int { return len(g.Genes()) }

// Clone returns a deep copy of the genome.
func (g Genome) Clone() Genome {
	c := make([]byte, len(g.Raw))
	copy(c, g.Raw)
	return Genome{Raw: c}
}

// FromGenes serializes a gene list into a canonical strand.
func FromGenes(version uint8, genes []Gene) Genome {
	buf := make([]byte, HeaderSize)
	buf[0] = version
	binary.BigEndian.PutUint16(buf[2:4], uint16(len(genes)))
	for _, gn := range genes {
		plen := len(gn.Payload)
		if plen > MaxPayloadLen {
			plen = MaxPayloadLen
		}
		var h [GeneHeaderSize]byte
		binary.BigEndian.PutUint16(h[0:2], gn.ID)
		h[2] = gn.Flags
		h[3] = byte(plen)
		buf = append(buf, h[:]...)
		buf = append(buf, gn.Payload[:plen]...)
	}
	return Genome{Raw: buf}
}

// Parse validates raw bytes as a strand and returns the genome. It enforces that
// the header is present and every declared gene is fully contained (no truncated
// tail), so malformed input is rejected at the boundary rather than silently
// trimmed.
func Parse(raw []byte) (Genome, error) {
	if len(raw) < HeaderSize {
		return Genome{}, fmt.Errorf("genome shorter than header (%d bytes)", len(raw))
	}
	pos := HeaderSize
	for pos < len(raw) {
		if pos+GeneHeaderSize > len(raw) {
			return Genome{}, fmt.Errorf("truncated gene header at byte %d", pos)
		}
		plen := int(raw[pos+3])
		end := pos + GeneHeaderSize + plen
		if end > len(raw) {
			return Genome{}, fmt.Errorf("truncated gene payload at byte %d", pos)
		}
		pos = end
	}
	return Genome{Raw: raw}, nil
}

// ExtractBits reads bitWidth bits (MSB-first) from data starting at byteOffset
// bytes + bitOffset bits. The result is right-aligned. Bits past the end read
// as 0 (matches the original semantics, now scoped to a gene payload).
func ExtractBits(data []byte, byteOffset, bitOffset, bitWidth int) uint64 {
	if bitWidth <= 0 || bitWidth > 64 {
		return 0
	}
	startBit := byteOffset*8 + bitOffset
	var v uint64
	for i := 0; i < bitWidth; i++ {
		bp := startBit + i
		byteIdx := bp / 8
		if byteIdx < 0 || byteIdx >= len(data) {
			v <<= 1
			continue
		}
		bit := (data[byteIdx] >> uint(7-(bp%8))) & 1
		v = (v << 1) | uint64(bit)
	}
	return v
}
