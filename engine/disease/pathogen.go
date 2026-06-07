package disease

import (
	"fmt"
	"os"

	"gopkg.in/yaml.v3"
)

// Pathogen defines a transmissible disease and its epidemiological traits.
type Pathogen struct {
	Name string `yaml:"name"`

	// Transmissibility is the base per-contact infection probability at zero
	// distance against a non-resistant host.
	Transmissibility float64 `yaml:"transmissibility"`
	// Range is the maximum distance over which transmission can occur.
	Range float64 `yaml:"range"`

	// SEIRD timing, in ticks.
	IncubationTicks int `yaml:"incubation_ticks"` // E → I
	InfectiousTicks int `yaml:"infectious_ticks"` // I → (R or D)

	// Virulence is the per-tick energy drain while infectious.
	Virulence float64 `yaml:"virulence"`
	// Lethality is the probability of death (vs recovery) resolved at the end of
	// the infectious period.
	Lethality float64 `yaml:"lethality"`
	// ImmunityTicks is how long recovery confers immunity (0 = permanent).
	ImmunityTicks int `yaml:"immunity_ticks"`

	// ResistanceTrait names a host trait whose value (0..1) reduces susceptibility.
	ResistanceTrait string `yaml:"resistance_trait"`
}

type pathogensFile struct {
	Pathogens []Pathogen `yaml:"pathogens"`
}

// Registry indexes pathogen definitions by name.
type Registry struct {
	pathogens []Pathogen
	byName    map[string]*Pathogen
}

// LoadRegistry reads pathogen definitions from a YAML file.
func LoadRegistry(path string) (*Registry, error) {
	data, err := os.ReadFile(path)
	if err != nil {
		return nil, fmt.Errorf("read diseases file: %w", err)
	}
	var pf pathogensFile
	if err := yaml.Unmarshal(data, &pf); err != nil {
		return nil, fmt.Errorf("parse diseases yaml: %w", err)
	}
	r := &Registry{
		pathogens: pf.Pathogens,
		byName:    make(map[string]*Pathogen, len(pf.Pathogens)),
	}
	for i := range r.pathogens {
		p := &r.pathogens[i]
		if p.Name == "" {
			return nil, fmt.Errorf("pathogen %d has empty name", i)
		}
		r.byName[p.Name] = p
	}
	return r, nil
}

// All returns every pathogen definition.
func (r *Registry) All() []Pathogen { return r.pathogens }

// ByName returns the pathogen with the given name, or nil.
func (r *Registry) ByName(name string) *Pathogen { return r.byName[name] }
