package entity

import (
	"alife-engine/disease"
	"alife-engine/genome"
)

// Sex distinguishes mating roles.
type Sex int

const (
	Female Sex = iota
	Male
)

// Entity is a single organism in the simulation. It is diploid (two genomes) and
// carries its expressed trait set plus runtime state.
type Entity struct {
	ID      int           // internal id; also used as the spatial-grid slice index
	UUID    string        // stable external identity shared with the API/frontend
	GenomeA genome.Genome // inherited from parent A
	GenomeB genome.Genome // inherited from parent B
	Traits  genome.Traits

	X, Y   float64
	Energy float64
	Age    int
	Sex    Sex
	Alive  bool

	Generation int

	// PoolID is the spawn pool that seeded this entity's founder lineage; OwnerID
	// is the user who owns that pool. Both are inherited by offspring so lineage
	// and leaderboards can attribute descendants to a player.
	PoolID  string
	OwnerID string

	// ParentA/ParentB are the UUIDs of the parents (empty for seeded founders).
	ParentA string
	ParentB string

	// Infection is nil when the entity has never been exposed.
	Infection *disease.Infection

	// MatingCooldown counts down ticks until the entity can mate again.
	MatingCooldown int
}

// Express (re)computes the entity's trait set from its genomes.
func (e *Entity) Express(reg *genome.TraitRegistry) {
	e.Traits = reg.Express(&e.GenomeA, &e.GenomeB)
}

// TraitNum returns the numeric value of a trait (0 if absent).
func (e *Entity) TraitNum(name string) float64 {
	if v, ok := e.Traits[name]; ok {
		return v.Raw
	}
	return 0
}

// TraitEnum returns the enum value of a trait ("" if absent).
func (e *Entity) TraitEnum(name string) string {
	if v, ok := e.Traits[name]; ok {
		return v.Enum
	}
	return ""
}

// TraitBool returns the boolean value of a trait (false if absent).
func (e *Entity) TraitBool(name string) bool {
	if v, ok := e.Traits[name]; ok {
		return v.Bool
	}
	return false
}

// Infected reports whether the entity currently carries an active infection.
func (e *Entity) Infected() bool {
	return e.Infection != nil && (e.Infection.State == disease.Exposed || e.Infection.State == disease.Infectious)
}

// Kill marks the entity dead.
func (e *Entity) Kill() {
	e.Alive = false
	e.Energy = 0
}
