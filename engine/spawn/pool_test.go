package spawn

import (
	"math/rand"
	"testing"

	"alife-engine/entity"
	"alife-engine/genome"
	"alife-engine/wire"
)

func templateGenomeB64() string {
	g := genome.FromGenes(1, []genome.Gene{{ID: 1, Payload: []byte{0x40}}})
	return wire.EncodeStrand(&g)
}

func testParams() SeedParams {
	return SeedParams{World: World{Width: 100, Height: 100}, Version: 1, InitialEnergy: 50}
}

func TestFractionalRateAccumulates(t *testing.T) {
	r := NewRegistry()
	if err := r.Upsert(wire.PoolSpec{
		ID: "p1", OwnerID: "u1", Enabled: true, RatePerTick: 0.5,
		Zone:   wire.Zone{MinX: 0, MinY: 0, MaxX: 10, MaxY: 10},
		Genome: templateGenomeB64(),
	}, World{Width: 100, Height: 100}); err != nil {
		t.Fatalf("upsert: %v", err)
	}
	pop := entity.NewPopulation()
	rng := rand.New(rand.NewSource(1))

	total := 0
	for i := 0; i < 10; i++ {
		total += len(r.SeedDue(pop, rng, testParams()))
	}
	// 0.5/tick over 10 ticks ~ 5 founders.
	if total != 5 {
		t.Fatalf("expected 5 founders from rate 0.5 over 10 ticks, got %d", total)
	}
}

func TestCapEnforced(t *testing.T) {
	r := NewRegistry()
	_ = r.Upsert(wire.PoolSpec{
		ID: "p1", OwnerID: "u1", Enabled: true, RatePerTick: 5, Cap: 3,
		Zone:   wire.Zone{MinX: 0, MinY: 0, MaxX: 10, MaxY: 10},
		Genome: templateGenomeB64(),
	}, World{Width: 100, Height: 100})
	pop := entity.NewPopulation()
	rng := rand.New(rand.NewSource(2))

	// Founders must be marked with the pool id and alive for liveCount to work.
	for i := 0; i < 5; i++ {
		for _, e := range r.SeedDue(pop, rng, testParams()) {
			e.Alive = true
		}
	}
	if got := pop.AliveCount(); got != 3 {
		t.Fatalf("cap 3 should limit population to 3, got %d", got)
	}
}

func TestZoneBounds(t *testing.T) {
	r := NewRegistry()
	_ = r.Upsert(wire.PoolSpec{
		ID: "p1", OwnerID: "u1", Enabled: true, RatePerTick: 1,
		Zone:   wire.Zone{MinX: 20, MinY: 30, MaxX: 25, MaxY: 35},
		Genome: templateGenomeB64(),
	}, World{Width: 100, Height: 100})
	pop := entity.NewPopulation()
	rng := rand.New(rand.NewSource(3))
	for i := 0; i < 20; i++ {
		for _, e := range r.SeedDue(pop, rng, testParams()) {
			if e.X < 20 || e.X > 25 || e.Y < 30 || e.Y > 35 {
				t.Fatalf("founder spawned outside zone: (%v,%v)", e.X, e.Y)
			}
		}
	}
}

func TestGlobalCapStopsSeeding(t *testing.T) {
	r := NewRegistry()
	_ = r.Upsert(wire.PoolSpec{
		ID: "p1", OwnerID: "u1", Enabled: true, RatePerTick: 100,
		Zone:   wire.Zone{MinX: 0, MinY: 0, MaxX: 10, MaxY: 10},
		Genome: templateGenomeB64(),
	}, World{Width: 100, Height: 100})
	pop := entity.NewPopulation()
	rng := rand.New(rand.NewSource(4))
	p := testParams()
	p.GlobalCap = 7
	for _, e := range r.SeedDue(pop, rng, p) {
		e.Alive = true
	}
	if got := pop.AliveCount(); got > 7 {
		t.Fatalf("global cap 7 exceeded: %d", got)
	}
}
