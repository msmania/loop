package simulation

import (
	"fmt"
	"math/rand"
	"os"

	"alife-engine/disease"
	"alife-engine/entity"
	"alife-engine/events"
	"alife-engine/genome"
	"alife-engine/spatial"
	"alife-engine/spawn"
	"alife-engine/wire"

	"github.com/google/uuid"
	"gopkg.in/yaml.v3"
)

// ---- Configuration (rules.yaml) ----

// WorldRules describes the simulation space.
type WorldRules struct {
	Width       float64 `yaml:"width"`
	Height      float64 `yaml:"height"`
	CellSize    float64 `yaml:"cell_size"`
	MaxEntities int     `yaml:"max_entities"` // global living-population ceiling (0 = unlimited)
}

// EnergyRules govern metabolism, food, movement cost and lifespan.
type EnergyRules struct {
	Initial         float64 `yaml:"initial"`
	Max             float64 `yaml:"max"`
	BaseDecay       float64 `yaml:"base_decay"`
	MetabolismTrait string  `yaml:"metabolism_trait"`
	FoodPerTick     float64 `yaml:"food_per_tick"`
	MoveCost        float64 `yaml:"move_cost"`
	MaxAge          int     `yaml:"max_age"`
	SpeedTrait      string  `yaml:"speed_trait"`
	VisionTrait     string  `yaml:"vision_trait"`
}

// CombatRules govern fighting between entities.
type CombatRules struct {
	Enabled         bool    `yaml:"enabled"`
	Range           float64 `yaml:"range"`
	AggressionTrait string  `yaml:"aggression_trait"`
	StrengthTrait   string  `yaml:"strength_trait"`
	SizeTrait       string  `yaml:"size_trait"`
	Damage          float64 `yaml:"damage"`
	AggressionMin   float64 `yaml:"aggression_min"`
}

// MatingRules govern reproduction.
type MatingRules struct {
	Enabled         bool    `yaml:"enabled"`
	Range           float64 `yaml:"range"`
	MaturityAge     int     `yaml:"maturity_age"`
	EnergyThreshold float64 `yaml:"energy_threshold"`
	EnergyCost      float64 `yaml:"energy_cost"`
	Cooldown        int     `yaml:"cooldown"`
	FertilityTrait  string  `yaml:"fertility_trait"`
	SameSexAllowed  bool    `yaml:"same_sex_allowed"`
	OffspringEnergy float64 `yaml:"offspring_energy"`
}

// PredationRules govern predator/prey interactions.
type PredationRules struct {
	Enabled          bool     `yaml:"enabled"`
	Range            float64  `yaml:"range"`
	DietTrait        string   `yaml:"diet_trait"`
	SizeTrait        string   `yaml:"size_trait"`
	SpeedTrait       string   `yaml:"speed_trait"`
	CamouflageTrait  string   `yaml:"camouflage_trait"`
	EnergyGainFactor float64  `yaml:"energy_gain_factor"`
	PredatorDiets    []string `yaml:"predator_diets"`
}

// DiseaseRules govern infection seeding and resistance lookup.
type DiseaseRules struct {
	Enabled         bool   `yaml:"enabled"`
	ResistanceTrait string `yaml:"resistance_trait"`
	SeedPathogen    string `yaml:"seed_pathogen"`
	SeedCount       int    `yaml:"seed_count"`
}

// CrossoverCfg mirrors genome.CrossoverConfig with yaml tags.
type CrossoverCfg struct {
	GeneSwitchProb float64 `yaml:"gene_switch_prob"`
	SuppressMult   float64 `yaml:"suppress_mult"`
}

func (c CrossoverCfg) toGenome() genome.CrossoverConfig {
	return genome.CrossoverConfig{
		GeneSwitchProb: c.GeneSwitchProb,
		SuppressMult:   c.SuppressMult,
	}
}

// MutationCfg mirrors genome.MutationConfig with yaml tags. CodingIDs is filled
// in from the trait registry at simulation construction.
type MutationCfg struct {
	PointExonRate               float64 `yaml:"point_exon_rate"`
	PointIntronRate             float64 `yaml:"point_intron_rate"`
	ActivatedIntronUsesExonRate bool    `yaml:"activated_intron_uses_exon_rate"`
	DupProb                     float64 `yaml:"dup_prob"`
	DelProb                     float64 `yaml:"del_prob"`
	InsProb                     float64 `yaml:"ins_prob"`
	ActivateProb                float64 `yaml:"activate_prob"`
	MaxGenes                    int     `yaml:"max_genes"`
}

func (c MutationCfg) toGenome() genome.MutationConfig {
	return genome.MutationConfig{
		PointExonRate:               c.PointExonRate,
		PointIntronRate:             c.PointIntronRate,
		ActivatedIntronUsesExonRate: c.ActivatedIntronUsesExonRate,
		DupProb:                     c.DupProb,
		DelProb:                     c.DelProb,
		InsProb:                     c.InsProb,
		ActivateProb:                c.ActivateProb,
		MaxGenes:                    c.MaxGenes,
	}
}

// Rules is the full simulation configuration.
type Rules struct {
	Seed              int64              `yaml:"seed"`
	GenomeVersion     uint8              `yaml:"genome_version"`
	InitialPopulation int                `yaml:"initial_population"`
	World             WorldRules         `yaml:"world"`
	Energy            EnergyRules        `yaml:"energy"`
	Combat            CombatRules        `yaml:"combat"`
	Mating            MatingRules        `yaml:"mating"`
	Predation         PredationRules     `yaml:"predation"`
	Disease           DiseaseRules       `yaml:"disease"`
	Crossover         CrossoverCfg       `yaml:"crossover"`
	Mutation          MutationCfg        `yaml:"mutation"`
	Events            []events.EventRule `yaml:"events"`
}

// LoadRules reads simulation rules from a YAML file.
func LoadRules(path string) (*Rules, error) {
	data, err := os.ReadFile(path)
	if err != nil {
		return nil, fmt.Errorf("read rules file: %w", err)
	}
	var r Rules
	if err := yaml.Unmarshal(data, &r); err != nil {
		return nil, fmt.Errorf("parse rules yaml: %w", err)
	}
	return &r, nil
}

// ---- Simulation ----

// Stats holds per-tick telemetry.
type Stats struct {
	Tick       int
	Alive      int
	Births     int
	Deaths     int
	Infected   int
	Recovered  int
	MeanEnergy float64
	MaxGen     int
	DietCounts map[string]int
}

// Frame bundles the non-telemetry output of a tick: the interaction and
// lifecycle events produced this step, for visualization and lineage projection.
type Frame struct {
	Events []wire.Event
}

// Simulation owns all engine state. It is single-owner: every field is mutated
// only from the goroutine that calls Step (and the control methods), so it needs
// no synchronization.
type Simulation struct {
	Rules     *Rules
	Traits    *genome.TraitRegistry
	Pathogens *disease.Registry
	Pop       *entity.Population
	Grid      *spatial.Grid
	Events    *events.Manager
	Spawn     *spawn.Registry
	RNG       *rand.Rand

	crossover genome.CrossoverConfig
	mutation  genome.MutationConfig

	tick      int
	Last      Stats
	curEvents []wire.Event // events accumulated during the in-progress tick
	newUUID   func() string
	Logf      func(format string, args ...any)
}

// New builds a simulation from loaded configuration.
func New(rules *Rules, traits *genome.TraitRegistry, pathogens *disease.Registry) *Simulation {
	rng := rand.New(rand.NewSource(rules.Seed))
	s := &Simulation{
		Rules:     rules,
		Traits:    traits,
		Pathogens: pathogens,
		Pop:       entity.NewPopulation(),
		Grid:      spatial.NewGrid(rules.World.Width, rules.World.Height, rules.World.CellSize),
		Events:    events.NewManager(rules.Events, pathogens),
		Spawn:     spawn.NewRegistry(),
		RNG:       rng,
		crossover: rules.Crossover.toGenome(),
		mutation:  rules.Mutation.toGenome(),
		newUUID:   uuid.NewString,
		Logf:      func(string, ...any) {},
	}
	// Coding gene ids feed intron-activation (gene birth) during mutation.
	s.mutation.CodingIDs = traits.CodingGeneIDs()
	// Route every death the events manager triggers (bottleneck) through the
	// same path interaction deaths use, so it emits a death event with a cause.
	s.Events.OnKill = func(e *entity.Entity, cause string) { s.kill(e, cause) }
	// Surface fired environmental events to the frame for the frontend.
	s.Events.Trigger = func(name string) { s.emit(wire.Event{K: "env", Name: name}) }
	return s
}

// Seed populates the world with random "wild" founder entities. These have no
// owner or spawn pool and deliberately do NOT emit birth events — they are
// ambient life, not player-tracked lineage roots (spawn-pool founders are).
func (s *Simulation) Seed() {
	for i := 0; i < s.Rules.InitialPopulation; i++ {
		e := s.Pop.Spawn()
		e.UUID = s.newUUID()
		e.GenomeA = genome.RandomGenome(s.Traits, s.Rules.GenomeVersion, s.RNG)
		e.GenomeB = genome.RandomGenome(s.Traits, s.Rules.GenomeVersion, s.RNG)
		// Founders carry no deleterious load; lethal/deleterious alleles emerge
		// only through mutation over generations.
		clearDeleterious(&e.GenomeA, s.Traits)
		clearDeleterious(&e.GenomeB, s.Traits)
		e.Express(s.Traits)
		e.X = s.RNG.Float64() * s.Rules.World.Width
		e.Y = s.RNG.Float64() * s.Rules.World.Height
		e.Energy = s.Rules.Energy.Initial
		if s.RNG.Intn(2) == 1 {
			e.Sex = entity.Male
		}
		e.Generation = 0
	}
	// Seed disease if configured.
	if s.Rules.Disease.Enabled && s.Pathogens != nil && s.Rules.Disease.SeedPathogen != "" {
		if p := s.Pathogens.ByName(s.Rules.Disease.SeedPathogen); p != nil {
			living := s.Pop.Living()
			s.RNG.Shuffle(len(living), func(i, j int) { living[i], living[j] = living[j], living[i] })
			for i := 0; i < s.Rules.Disease.SeedCount && i < len(living); i++ {
				living[i].Infection = disease.NewExposure(p)
			}
		}
	}
}

// rebuildGrid refreshes the spatial index over the current living entities and
// returns the snapshot slice; grid IDs are indices into that slice.
func (s *Simulation) rebuildGrid() []*entity.Entity {
	living := s.Pop.Living()
	s.Grid.Clear()
	for i, e := range living {
		s.Grid.Insert(i, e.X, e.Y)
	}
	return living
}

// Step advances the simulation by one tick and returns telemetry plus the frame
// of events produced this tick.
func (s *Simulation) Step() (Stats, Frame) {
	st := Stats{Tick: s.tick}

	// 1. Environmental events (fired triggers append env events via Trigger).
	mods := s.Events.Step(s.tick, s.Pop, s.RNG)

	// 1b. Spawn-pool seeding: owned founders enter the world and emit births.
	s.seedPools()

	// 2. Spatial index over the living population.
	living := s.rebuildGrid()

	// 3. Movement.
	s.move(living)

	// 4. Local interactions (uses fresh neighbor queries per entity).
	born := s.interactions(living, &st)

	// 5. Disease transmission and progression.
	if s.Rules.Disease.Enabled {
		s.stepDiseases(living, &st)
	}

	// 6. Metabolism, food, aging, and death resolution.
	s.stepEnergy(living, mods, &st)

	// 7. Integrate newborns and compact the dead.
	for _, c := range born {
		s.Pop.Add(c)
	}
	st.Deaths += s.Pop.RemoveDead()

	// Aggregate telemetry and snapshot the frame's events. curEvents is reset
	// AFTER building the frame so that commands applied between ticks (e.g.
	// seed_now births) accumulate into the next tick's frame rather than being
	// discarded.
	s.summarize(&st)
	frame := Frame{Events: append([]wire.Event(nil), s.curEvents...)}
	s.curEvents = s.curEvents[:0]
	s.tick++
	s.Last = st
	return st, frame
}

// seedPools advances spawn pools, expressing and announcing each new founder.
func (s *Simulation) seedPools() {
	founders := s.Spawn.SeedDue(s.Pop, s.RNG, s.seedParams())
	for _, e := range founders {
		s.initFounder(e)
	}
}

// initFounder finalizes a freshly seeded founder and emits its birth event.
func (s *Simulation) initFounder(e *entity.Entity) {
	e.UUID = s.newUUID()
	e.Express(s.Traits)
	s.emit(wire.Event{
		K:     "birth",
		ID:    e.UUID,
		Gen:   0,
		Owner: e.OwnerID,
		Diet:  e.TraitEnum(s.Rules.Predation.DietTrait),
		X:     e.X,
		Y:     e.Y,
	})
}

func (s *Simulation) seedParams() spawn.SeedParams {
	return spawn.SeedParams{
		World:         spawn.World{Width: s.Rules.World.Width, Height: s.Rules.World.Height},
		Version:       s.Rules.GenomeVersion,
		InitialEnergy: s.Rules.Energy.Initial,
		GlobalCap:     s.Rules.World.MaxEntities,
	}
}

// Run advances the simulation up to maxTicks, stopping early on extinction.
// reportEvery controls how often Logf is called (0 = never). Retained for batch
// / offline use; the live server drives Step directly.
func (s *Simulation) Run(maxTicks, reportEvery int) {
	for i := 0; i < maxTicks; i++ {
		st, _ := s.Step()
		if reportEvery > 0 && (st.Tick%reportEvery == 0) {
			s.Logf("tick=%d alive=%d births=%d deaths=%d infected=%d meanE=%.1f maxGen=%d",
				st.Tick, st.Alive, st.Births, st.Deaths, st.Infected, st.MeanEnergy, st.MaxGen)
		}
		if st.Alive == 0 {
			s.Logf("extinction at tick %d", st.Tick)
			return
		}
	}
}

// summarize computes population-level aggregates for the tick.
func (s *Simulation) summarize(st *Stats) {
	var sumE float64
	n := 0
	dietTrait := s.Rules.Predation.DietTrait
	diets := make(map[string]int)
	for _, e := range s.Pop.Entities {
		if !e.Alive {
			continue
		}
		n++
		sumE += e.Energy
		if e.Generation > st.MaxGen {
			st.MaxGen = e.Generation
		}
		if e.Infected() {
			st.Infected++
		}
		if e.Infection != nil && e.Infection.State == disease.Recovered {
			st.Recovered++
		}
		if dietTrait != "" {
			if d := e.TraitEnum(dietTrait); d != "" {
				diets[d]++
			}
		}
	}
	st.Alive = n
	st.DietCounts = diets
	if n > 0 {
		st.MeanEnergy = sumE / float64(n)
	}
}

// emit appends an event to the in-progress tick's frame.
func (s *Simulation) emit(e wire.Event) { s.curEvents = append(s.curEvents, e) }

// kill marks an entity dead and records a death event with its cause. All deaths
// in the simulation flow through here so the API receives a complete death feed.
func (s *Simulation) kill(e *entity.Entity, cause string) {
	if !e.Alive {
		return
	}
	e.Kill()
	s.emit(wire.Event{K: "death", ID: e.UUID, Cause: cause, X: e.X, Y: e.Y})
}

// CurrentTick returns the number of completed ticks.
func (s *Simulation) CurrentTick() int { return s.tick }

// clearDeleterious drops every deleterious/lethal gene from a genome so that
// founder organisms start free of genetic load; such alleles re-enter the
// population only through later mutation.
func clearDeleterious(g *genome.Genome, reg *genome.TraitRegistry) {
	bad := reg.DeleteriousGeneIDs()
	if len(bad) == 0 {
		return
	}
	genes := g.GenesCopy()
	kept := genes[:0]
	for _, gn := range genes {
		if !bad[gn.ID] {
			kept = append(kept, gn)
		}
	}
	*g = genome.FromGenes(g.Version(), kept)
}
