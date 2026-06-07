// Package spawn manages user-owned spawn pools: zones that seed founder entities
// carrying a designed genome into the shared world over time.
package spawn

import (
	"math/rand"

	"alife-engine/entity"
	"alife-engine/genome"
	"alife-engine/wire"
)

// Pool is a live spawn pool owned by the simulation goroutine.
type Pool struct {
	Spec    wire.PoolSpec
	zone    wire.Zone // clamped to world bounds
	genomeA genome.Genome
	genomeB genome.Genome

	accumulator float64 // carries fractional spawn budget across ticks
	liveCount   int     // living entities attributable to this pool (recomputed per tick)
}

// World describes the bounds spawn pools operate within.
type World struct {
	Width, Height float64
}

// SeedParams carries the per-tick context SeedDue needs.
type SeedParams struct {
	World         World
	Version       uint8
	InitialEnergy float64
	GlobalCap     int // 0 = unlimited; total living population ceiling
}

// Registry owns all spawn pools. It is only ever accessed from the simulation
// goroutine, so it needs no synchronization.
type Registry struct {
	pools map[string]*Pool
	order []string // stable iteration order for deterministic seeding
}

// NewRegistry returns an empty pool registry.
func NewRegistry() *Registry {
	return &Registry{pools: make(map[string]*Pool)}
}

// Upsert adds or replaces a pool from a spec. The genome payload is decoded into
// a diploid pair (homozygous when an 80-byte template is supplied). Returns an
// error if the genome payload is malformed.
func (r *Registry) Upsert(spec wire.PoolSpec, w World) error {
	a, b, err := wire.DecodeDiploid(spec.Genome)
	if err != nil {
		return err
	}
	existing := r.pools[spec.ID]
	p := &Pool{
		Spec:    spec,
		zone:    clampZone(spec.Zone, w.Width, w.Height),
		genomeA: a,
		genomeB: b,
	}
	if existing != nil {
		p.accumulator = existing.accumulator // preserve fractional progress on update
	} else {
		r.order = append(r.order, spec.ID)
	}
	r.pools[spec.ID] = p
	return nil
}

// Remove deletes a pool by id.
func (r *Registry) Remove(id string) {
	if _, ok := r.pools[id]; !ok {
		return
	}
	delete(r.pools, id)
	for i, pid := range r.order {
		if pid == id {
			r.order = append(r.order[:i], r.order[i+1:]...)
			break
		}
	}
}

// Clear removes every pool (used on world reset).
func (r *Registry) Clear() {
	r.pools = make(map[string]*Pool)
	r.order = nil
}

// LiveCounts returns the current living count per pool id.
func (r *Registry) LiveCounts() map[string]int {
	out := make(map[string]int, len(r.pools))
	for id, p := range r.pools {
		out[id] = p.liveCount
	}
	return out
}

// recountLive refreshes each pool's liveCount from the population.
func (r *Registry) recountLive(pop *entity.Population) {
	for _, p := range r.pools {
		p.liveCount = 0
	}
	for _, e := range pop.Entities {
		if !e.Alive || e.PoolID == "" {
			continue
		}
		if p, ok := r.pools[e.PoolID]; ok {
			p.liveCount++
		}
	}
}

// SeedDue advances each enabled pool's spawn budget and creates founders. It
// returns the newly spawned (un-expressed) entities; the caller expresses traits
// and emits birth events. Founders are added to the population here.
func (r *Registry) SeedDue(pop *entity.Population, rng *rand.Rand, p SeedParams) []*entity.Entity {
	r.recountLive(pop)
	var born []*entity.Entity
	for _, id := range r.order {
		pool := r.pools[id]
		if pool == nil || !pool.Spec.Enabled || pool.Spec.RatePerTick <= 0 {
			continue
		}
		pool.accumulator += pool.Spec.RatePerTick
		for pool.accumulator >= 1.0 {
			pool.accumulator -= 1.0
			if pool.Spec.Cap > 0 && pool.liveCount >= pool.Spec.Cap {
				break
			}
			if p.GlobalCap > 0 && pop.AliveCount()+len(born) >= p.GlobalCap {
				return born
			}
			e := r.makeFounder(pool, pop, rng, p)
			born = append(born, e)
			pool.liveCount++
		}
	}
	return born
}

// SeedNow forces an immediate burst of up to count founders from a pool,
// respecting the pool cap and global cap. Returns the spawned entities.
func (r *Registry) SeedNow(id string, count int, pop *entity.Population, rng *rand.Rand, p SeedParams) []*entity.Entity {
	pool := r.pools[id]
	if pool == nil || count <= 0 {
		return nil
	}
	r.recountLive(pop)
	var born []*entity.Entity
	for i := 0; i < count; i++ {
		if pool.Spec.Cap > 0 && pool.liveCount >= pool.Spec.Cap {
			break
		}
		if p.GlobalCap > 0 && pop.AliveCount()+len(born) >= p.GlobalCap {
			break
		}
		e := r.makeFounder(pool, pop, rng, p)
		born = append(born, e)
		pool.liveCount++
	}
	return born
}

// makeFounder creates and registers a generation-0 entity from a pool template.
func (r *Registry) makeFounder(pool *Pool, pop *entity.Population, rng *rand.Rand, p SeedParams) *entity.Entity {
	e := pop.Spawn()
	// Clone so each founder owns its genome bytes (genomes are variable-length
	// slices; founders must not share a backing array with the pool template).
	e.GenomeA = pool.genomeA.Clone()
	e.GenomeB = pool.genomeB.Clone()
	e.X, e.Y = sampleZone(pool.zone, rng)
	e.Energy = p.InitialEnergy
	e.Generation = 0
	e.PoolID = pool.Spec.ID
	e.OwnerID = pool.Spec.OwnerID
	if rng.Intn(2) == 1 {
		e.Sex = entity.Male
	}
	return e
}
