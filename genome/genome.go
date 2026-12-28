// Package genome defines the genome of an entity, how it is inherited and how
// it is translated into traits.
//
// An entity has two strands of DNA, one from each parent. A strand is a
// sequence of the letters A, C, G and T, of any length up to MaxLen. No
// position in it stands for a trait: see express.go for how it is read.
package genome

import (
	"bytes"
	"errors"
	"fmt"
	"math/rand/v2"
	"strings"
)

const (
	letters = "ACGT"

	founderLen = 600  // letters in a strand of a random genome
	MaxLen     = 2000 // a gamete is cut off here

	crossoverRate = 1.0 / 300 // chance per letter that a gamete switches source strand
	anchorLen     = 12        // letters that must match for strands to line up

	// Chances of a mutation. The first two are per letter, the last per gamete.
	substitutionRate = 0.002
	indelRate        = 0.0002 // 1 to maxIndel letters are added or lost
	maxIndel         = 3
	segmentRate      = 0.02 // up to maxSegment letters are doubled or lost
	maxSegment       = 150
)

// Strand is a sequence of the letters A, C, G and T.
type Strand string

// Genome is the pair of strands of an entity.
type Genome [2]Strand

// Random returns a genome of two unrelated random strands.
func Random(rng *rand.Rand) Genome {
	return Genome{Strand(randomLetters(rng, founderLen)), Strand(randomLetters(rng, founderLen))}
}

func randomLetters(rng *rand.Rand, n int) []byte {
	b := make([]byte, n)
	for i := range b {
		b[i] = letters[rng.IntN(4)]
	}
	return b
}

// Gamete recombines the two strands into the one a child inherits.
func (g Genome) Gamete(rng *rand.Rand, mutate bool) Strand {
	out := g.recombine(rng)
	if mutate {
		out = mutated(out, rng)
	}
	return Strand(out[:min(len(out), MaxLen)])
}

// recombine copies one strand and now and then continues on the other one.
func (g Genome) recombine(rng *rand.Rand) []byte {
	src := rng.IntN(2)
	out := make([]byte, 0, len(g[src])+maxSegment)
	for i := 0; i < len(g[src]) && len(out) < MaxLen; i++ {
		if rng.Float64() < crossoverRate {
			if j := lineUp(g[src], g[1-src], i); j >= 0 {
				i, src = j, 1-src
			}
		}
		out = append(out, g[src][i])
	}
	return out
}

// lineUp finds the place in b that corresponds to a[i], or -1 if that is not
// clear. Letters added or lost have shifted related strands, so it looks for
// the same sequence, which must occur once in each. Strands with nothing in
// common, such as those of random genomes, can switch at the same position.
//
// This must be as likely from a to b as from b to a at every place. Otherwise
// genomes shrink or grow over the generations without any selection.
func lineUp(a, b Strand, i int) int {
	if i+anchorLen > len(a) {
		return -1
	}
	anchor := a[i : i+anchorLen]
	if j := find(b, anchor); j >= 0 {
		if find(b[j+1:], anchor) >= 0 || find(a, anchor) != i || find(a[i+1:], anchor) >= 0 {
			return -1
		}
		return j
	}
	if i+anchorLen > len(b) {
		return -1
	}
	for at := 0; at+anchorLen <= len(a); at += 2 * anchorLen {
		if find(b, a[at:at+anchorLen]) >= 0 {
			return -1
		}
	}
	return i
}

func find(s, part Strand) int { return strings.Index(string(s), string(part)) }

func mutated(s []byte, rng *rand.Rand) []byte {
	out := make([]byte, 0, len(s)+maxSegment)
	for i := 0; i < len(s); i++ {
		switch r := rng.Float64(); {
		case r < substitutionRate:
			// One of the three other letters.
			out = append(out, letters[(strings.IndexByte(letters, s[i])+1+rng.IntN(3))%4])
		case r < substitutionRate+indelRate/2:
			out = append(out, s[i])
			out = append(out, randomLetters(rng, 1+rng.IntN(maxIndel))...)
		case r < substitutionRate+indelRate:
			i += rng.IntN(maxIndel) // and the letter itself
		default:
			out = append(out, s[i])
		}
	}
	if len(out) > 0 && rng.Float64() < segmentRate {
		from := rng.IntN(len(out))
		to := min(from+1+rng.IntN(maxSegment), len(out))
		if rng.IntN(2) == 0 {
			out = append(out[:from], out[to:]...)
		} else {
			out = bytes.Join([][]byte{out[:to], out[from:]}, nil)
		}
	}
	return out
}

// String writes the strands with a slash between them, or only one if they
// are equal.
func (g Genome) String() string {
	if g[0] == g[1] {
		return string(g[0])
	}
	return string(g[0]) + "/" + string(g[1])
}

// Parse reads what String writes, in upper or lower case.
func Parse(s string) (Genome, error) {
	s = strings.ToUpper(strings.TrimSpace(s))
	if s == "" {
		return Genome{}, errors.New("genome is empty")
	}
	a, b, two := strings.Cut(s, "/")
	if !two {
		b = a
	}
	for _, strand := range []string{a, b} {
		if len(strand) > MaxLen {
			return Genome{}, fmt.Errorf("a strand can have %d letters, not %d", MaxLen, len(strand))
		}
		if strings.Trim(strand, letters) != "" {
			return Genome{}, errors.New("a genome is written in the letters A, C, G and T, with a / between its two strands")
		}
	}
	return Genome{Strand(a), Strand(b)}, nil
}
