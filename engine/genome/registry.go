package genome

import (
	"fmt"
	"os"

	"gopkg.in/yaml.v3"
)

// TraitDescriptor describes how to decode a single trait (locus) from the
// genome. It is loaded from traits.yaml. A trait is located by GeneID; its value
// is read from the matching gene's payload at (ByteOffset, BitOffset, BitWidth).
type TraitDescriptor struct {
	Name       string    `yaml:"name"`
	GeneID     int       `yaml:"gene_id"`     // locus tag (must be > 0; 0 is reserved for introns)
	ByteOffset int       `yaml:"byte_offset"` // byte offset within the gene payload
	BitOffset  int       `yaml:"bit_offset"`
	BitWidth   int       `yaml:"bit_width"`
	MapFunc    string    `yaml:"map_func"`
	Min        float64   `yaml:"min"`
	Max        float64   `yaml:"max"`
	Values     []string  `yaml:"values"`
	Steps      []float64 `yaml:"steps"`
	Dominance  string    `yaml:"dominance"`
	Tags       []string  `yaml:"tags"`
	// Deleterious-gene metadata.
	Severity      string `yaml:"severity"`       // "", "mild", "moderate", "lethal"
	DominanceType string `yaml:"dominance_type"` // "dominant_lethal", "recessive_lethal", ""
}

// payloadLen reports the minimum payload byte length a gene needs to hold this
// trait's field.
func (d *TraitDescriptor) payloadLen() int {
	return d.ByteOffset + (d.BitOffset+d.BitWidth+7)/8
}

// HasTag reports whether the descriptor carries the given tag.
func (d *TraitDescriptor) HasTag(tag string) bool {
	for _, t := range d.Tags {
		if t == tag {
			return true
		}
	}
	return false
}

// TraitValue is the decoded value of a trait. Only one representation is
// meaningful per trait, determined by its map_func, but Raw is always populated.
type TraitValue struct {
	Raw  float64
	Enum string
	Bool bool
}

// Traits maps trait names to their expressed values for an entity.
type Traits map[string]TraitValue

// TraitRegistry holds all trait descriptors and indexes for lookup.
type TraitRegistry struct {
	descriptors []TraitDescriptor
	byName      map[string]*TraitDescriptor
}

type traitsFile struct {
	Traits []TraitDescriptor `yaml:"traits"`
}

// LoadTraitRegistry reads trait descriptors from a YAML file.
func LoadTraitRegistry(path string) (*TraitRegistry, error) {
	data, err := os.ReadFile(path)
	if err != nil {
		return nil, fmt.Errorf("read traits file: %w", err)
	}
	var tf traitsFile
	if err := yaml.Unmarshal(data, &tf); err != nil {
		return nil, fmt.Errorf("parse traits yaml: %w", err)
	}
	return NewTraitRegistry(tf.Traits)
}

// NewTraitRegistry builds a registry from descriptors and validates them.
func NewTraitRegistry(descs []TraitDescriptor) (*TraitRegistry, error) {
	r := &TraitRegistry{
		descriptors: descs,
		byName:      make(map[string]*TraitDescriptor, len(descs)),
	}
	for i := range r.descriptors {
		d := &r.descriptors[i]
		if d.Name == "" {
			return nil, fmt.Errorf("trait %d has empty name", i)
		}
		if d.BitWidth < 1 || d.BitWidth > 8 {
			return nil, fmt.Errorf("trait %q: bit_width %d out of range 1-8", d.Name, d.BitWidth)
		}
		if d.GeneID <= 0 {
			return nil, fmt.Errorf("trait %q: gene_id must be > 0 (0 is reserved for introns)", d.Name)
		}
		if d.ByteOffset < 0 {
			return nil, fmt.Errorf("trait %q: byte_offset %d out of range", d.Name, d.ByteOffset)
		}
		if _, exists := r.byName[d.Name]; exists {
			return nil, fmt.Errorf("duplicate trait name %q", d.Name)
		}
		r.byName[d.Name] = d
	}
	return r, nil
}

// GeneSpec describes the canonical gene for a coding locus: its id and the
// payload length needed to hold every trait that maps to it.
type GeneSpec struct {
	ID         uint16
	PayloadLen int
}

// CodingGeneSpecs returns one spec per distinct coding gene id, sized to fit all
// traits at that locus. Used to build founder/random genomes.
func (r *TraitRegistry) CodingGeneSpecs() []GeneSpec {
	order := make([]uint16, 0)
	maxLen := make(map[uint16]int)
	for i := range r.descriptors {
		d := &r.descriptors[i]
		id := uint16(d.GeneID)
		if _, seen := maxLen[id]; !seen {
			order = append(order, id)
		}
		if pl := d.payloadLen(); pl > maxLen[id] {
			maxLen[id] = pl
		}
	}
	specs := make([]GeneSpec, 0, len(order))
	for _, id := range order {
		pl := maxLen[id]
		if pl < 1 {
			pl = 1
		}
		specs = append(specs, GeneSpec{ID: id, PayloadLen: pl})
	}
	return specs
}

// CodingGeneIDs returns the distinct coding gene ids (for mutation gene-birth).
func (r *TraitRegistry) CodingGeneIDs() []uint16 {
	specs := r.CodingGeneSpecs()
	ids := make([]uint16, len(specs))
	for i, s := range specs {
		ids[i] = s.ID
	}
	return ids
}

// DeleteriousGeneIDs returns the set of gene ids carrying deleterious/lethal
// metadata, so founders can be created free of genetic load.
func (r *TraitRegistry) DeleteriousGeneIDs() map[uint16]bool {
	out := make(map[uint16]bool)
	for i := range r.descriptors {
		d := &r.descriptors[i]
		if d.Severity != "" || d.DominanceType != "" {
			out[uint16(d.GeneID)] = true
		}
	}
	return out
}

// All returns every descriptor in registration order.
func (r *TraitRegistry) All() []TraitDescriptor { return r.descriptors }

// ByName returns the descriptor with the given name, or nil.
func (r *TraitRegistry) ByName(name string) *TraitDescriptor {
	return r.byName[name]
}

// ByTag returns all descriptors carrying the given tag.
func (r *TraitRegistry) ByTag(tag string) []TraitDescriptor {
	var out []TraitDescriptor
	for _, d := range r.descriptors {
		if d.HasTag(tag) {
			out = append(out, d)
		}
	}
	return out
}
