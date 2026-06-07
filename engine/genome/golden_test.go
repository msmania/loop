package genome

import (
	"encoding/base64"
	"encoding/json"
	"math"
	"os"
	"testing"
)

// TestGoldenVector pins the cross-language genome contract: the same 80 bytes
// must decode to the same diploid traits in Go and in the Python API. The shared
// fixture lives at repo-root testdata/golden_genome.json. If this test and the
// Python counterpart (tests/test_golden.py) disagree, the wire format diverged.
func TestGoldenVector(t *testing.T) {
	data, err := os.ReadFile("../../testdata/golden_genome.json")
	if err != nil {
		t.Skipf("golden fixture missing: %v", err)
	}
	// Enum traits are strings, numeric traits are floats; decode into a generic
	// map so both kinds round-trip.
	var raw struct {
		GenomeB64 string         `json:"genome_b64"`
		Traits    map[string]any `json:"traits"`
	}
	if err := json.Unmarshal(data, &raw); err != nil {
		t.Fatalf("golden json: %v", err)
	}

	reg, err := LoadTraitRegistry("../config/traits.yaml")
	if err != nil {
		t.Fatalf("traits: %v", err)
	}
	gb, err := base64.StdEncoding.DecodeString(raw.GenomeB64)
	if err != nil {
		t.Fatalf("bad golden genome base64: %v", err)
	}
	g, err := Parse(gb)
	if err != nil {
		t.Fatalf("bad golden genome: %v", err)
	}
	traits := reg.Express(&g, &g)

	for name, want := range raw.Traits {
		got := traits[name]
		switch w := want.(type) {
		case string:
			if got.Enum != w {
				t.Errorf("%s: got enum %q, want %q", name, got.Enum, w)
			}
		case float64:
			if math.Abs(got.Raw-w) > 1e-9 {
				t.Errorf("%s: got %v, want %v", name, got.Raw, w)
			}
		}
	}
}
