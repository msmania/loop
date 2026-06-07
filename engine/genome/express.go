package genome

import "math"

// decode converts a raw bit field into a TraitValue according to the descriptor's
// map_func.
func (d *TraitDescriptor) decode(raw uint64) TraitValue {
	maxRaw := float64((uint64(1) << uint(d.BitWidth)) - 1)
	norm := 0.0
	if maxRaw > 0 {
		norm = float64(raw) / maxRaw
	}

	switch d.MapFunc {
	case "linear":
		return TraitValue{Raw: d.Min + norm*(d.Max-d.Min)}

	case "sigmoid":
		// Map normalized [0,1] onto a logistic curve spanning roughly [-6,6].
		x := (norm*2 - 1) * 6
		s := 1.0 / (1.0 + math.Exp(-x))
		return TraitValue{Raw: d.Min + s*(d.Max-d.Min)}

	case "step":
		if len(d.Steps) == 0 {
			return TraitValue{Raw: float64(raw)}
		}
		idx := int(norm * float64(len(d.Steps)))
		if idx >= len(d.Steps) {
			idx = len(d.Steps) - 1
		}
		return TraitValue{Raw: d.Steps[idx]}

	case "enum":
		if len(d.Values) == 0 {
			return TraitValue{Raw: float64(raw)}
		}
		idx := int(raw) % len(d.Values)
		return TraitValue{Enum: d.Values[idx], Raw: float64(idx)}

	case "bool":
		b := raw != 0
		var rv float64
		if b {
			rv = 1
		}
		return TraitValue{Bool: b, Raw: rv}

	default:
		return TraitValue{Raw: float64(raw)}
	}
}

// copyValues decodes this trait from every matching gene copy in a strand.
func (d *TraitDescriptor) copyValues(genes []Gene) []TraitValue {
	id := uint16(d.GeneID)
	var out []TraitValue
	for i := range genes {
		if genes[i].ID != id {
			continue
		}
		raw := ExtractBits(genes[i].Payload, d.ByteOffset, d.BitOffset, d.BitWidth)
		out = append(out, d.decode(raw))
	}
	return out
}

// alleleValue aggregates this trait's copies within one strand into a single
// allele value (copy-number variation). With zero copies it falls back to the
// raw-0 decode, so a deleted locus reads as the minimum/absent value.
func (d *TraitDescriptor) alleleValue(genes []Gene) TraitValue {
	copies := d.copyValues(genes)
	if len(copies) == 0 {
		return d.decode(0)
	}
	if len(copies) == 1 {
		return copies[0]
	}
	switch d.MapFunc {
	case "bool":
		b := false
		for _, c := range copies {
			if c.Bool {
				b = true
				break
			}
		}
		return TraitValue{Bool: b, Raw: boolRaw(b)}
	case "enum":
		return copies[0] // first copy wins within a strand
	default: // numeric: aggregate copies by the trait's dominance rule
		switch d.Dominance {
		case "dominant":
			m := copies[0].Raw
			for _, c := range copies[1:] {
				m = math.Max(m, c.Raw)
			}
			return TraitValue{Raw: m}
		case "recessive":
			m := copies[0].Raw
			for _, c := range copies[1:] {
				m = math.Min(m, c.Raw)
			}
			return TraitValue{Raw: m}
		case "additive":
			// Sum copies (unclamped); the diploid combine clamps the total, so
			// duplicating an additive gene strengthens the trait up to its max.
			var sum float64
			for _, c := range copies {
				sum += c.Raw
			}
			return TraitValue{Raw: sum}
		default: // codominant: mean of copies
			var sum float64
			for _, c := range copies {
				sum += c.Raw
			}
			return TraitValue{Raw: sum / float64(len(copies))}
		}
	}
}

// AlleleActive reports whether at least one copy of this (deleterious) locus is
// expressed in the strand, used by lethal-gene checks.
func (d *TraitDescriptor) AlleleActive(genes []Gene) bool {
	for _, v := range d.copyValues(genes) {
		if d.MapFunc == "bool" {
			if v.Bool {
				return true
			}
		} else if v.Raw != 0 {
			return true
		}
	}
	return false
}

func boolRaw(b bool) float64 {
	if b {
		return 1
	}
	return 0
}

// clampRange constrains v to the descriptor's [Min,Max] window. When Max <= Min
// (e.g. an unconfigured range) the value is returned unchanged so non-ranged
// traits are unaffected.
func (d *TraitDescriptor) clampRange(v float64) float64 {
	if d.Max <= d.Min {
		return v
	}
	if v < d.Min {
		return d.Min
	}
	if v > d.Max {
		return d.Max
	}
	return v
}

// combine merges the two allele values for a trait using its dominance rule.
func (d *TraitDescriptor) combine(va, vb TraitValue) TraitValue {
	switch d.MapFunc {
	case "bool":
		var b bool
		switch d.Dominance {
		case "recessive":
			b = va.Bool && vb.Bool
		case "codominant", "additive":
			b = va.Bool || vb.Bool // any presence shows
		default: // dominant
			b = va.Bool || vb.Bool
		}
		var rv float64
		if b {
			rv = 1
		}
		return TraitValue{Bool: b, Raw: rv}

	case "enum":
		// For enums, dominance selects which allele is expressed.
		switch d.Dominance {
		case "recessive":
			return vb
		case "codominant":
			// Codominant enums express the lower-index ("stronger") allele.
			if va.Raw <= vb.Raw {
				return va
			}
			return vb
		default: // dominant / additive
			return va
		}

	default: // numeric (linear, sigmoid, step, raw)
		switch d.Dominance {
		case "dominant":
			return TraitValue{Raw: math.Max(va.Raw, vb.Raw)}
		case "recessive":
			return TraitValue{Raw: math.Min(va.Raw, vb.Raw)}
		case "additive":
			// True additive (polygenic) genetics: the two alleles sum, then the
			// result is clamped to the trait's configured range. A homozygote for
			// the max allele expresses up to Max, while two low alleles stay near
			// Min — averaging (codominant) cannot model this.
			return TraitValue{Raw: d.clampRange(va.Raw + vb.Raw)}
		case "codominant":
			return TraitValue{Raw: (va.Raw + vb.Raw) / 2}
		default:
			return TraitValue{Raw: (va.Raw + vb.Raw) / 2}
		}
	}
}

// Express computes the full expressed trait set from a diploid pair of genomes.
// Each strand's gene copies are aggregated (CNV), then the two alleles combine
// by dominance.
func (r *TraitRegistry) Express(a, b *Genome) Traits {
	genesA := a.Genes()
	genesB := b.Genes()
	out := make(Traits, len(r.descriptors))
	for i := range r.descriptors {
		d := &r.descriptors[i]
		out[d.Name] = d.combine(d.alleleValue(genesA), d.alleleValue(genesB))
	}
	return out
}
