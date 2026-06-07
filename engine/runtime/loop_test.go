package runtime

import (
	"context"
	"encoding/json"
	"testing"
	"time"

	"alife-engine/disease"
	"alife-engine/genome"
	"alife-engine/simulation"
	"alife-engine/wire"
)

func newTestSim(t *testing.T, initialPop int) *simulation.Simulation {
	t.Helper()
	traits, err := genome.LoadTraitRegistry("../config/traits.yaml")
	if err != nil {
		t.Fatalf("traits: %v", err)
	}
	path, err := disease.LoadRegistry("../config/diseases.yaml")
	if err != nil {
		t.Fatalf("diseases: %v", err)
	}
	rules, err := simulation.LoadRules("../config/rules.yaml")
	if err != nil {
		t.Fatalf("rules: %v", err)
	}
	rules.InitialPopulation = initialPop
	sim := simulation.New(rules, traits, path)
	sim.Seed()
	return sim
}

// waitForMessage reads one payload from ch or fails after timeout.
func waitForMessage(t *testing.T, ch <-chan []byte, timeout time.Duration, what string) []byte {
	t.Helper()
	select {
	case msg := <-ch:
		return msg
	case <-time.After(timeout):
		t.Fatalf("timed out waiting for %s", what)
		return nil
	}
}

func mustJSON(t *testing.T, v any) []byte {
	t.Helper()
	b, err := json.Marshal(v)
	if err != nil {
		t.Fatalf("marshal: %v", err)
	}
	return b
}

func TestEngineRunsPausesResumes(t *testing.T) {
	bus := NewMemBus()
	ch := wire.ChannelsFor("main")
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()

	statusCh, _ := bus.Subscribe(ctx, ch.Status)
	statsCh, _ := bus.Subscribe(ctx, ch.Stats)

	eng := NewEngine(newTestSim(t, 10), bus, Config{TickRate: 50, SnapshotHz: 25, StartRunning: true})
	go func() { _ = eng.Run(ctx) }()

	// Initial status confirms the command subscription is live.
	waitForMessage(t, statusCh, 2*time.Second, "initial status")
	// Stats should flow while running.
	waitForMessage(t, statsCh, 2*time.Second, "stats while running")

	// Pause and confirm the ack, then verify stats stop.
	_ = bus.Publish(ctx, ch.Commands, mustJSON(t, wire.Command{Type: "command", Cmd: wire.CmdPause}))
	waitForMessage(t, statusCh, 2*time.Second, "pause ack")
	drain(statsCh)
	select {
	case <-statsCh:
		t.Fatal("stats should not flow while paused")
	case <-time.After(300 * time.Millisecond):
	}

	// Resume and confirm stats flow again.
	_ = bus.Publish(ctx, ch.Commands, mustJSON(t, wire.Command{Type: "command", Cmd: wire.CmdPlay}))
	waitForMessage(t, statsCh, 2*time.Second, "stats after resume")
}

func TestSeedNowProducesBirths(t *testing.T) {
	bus := NewMemBus()
	ch := wire.ChannelsFor("main")
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()

	statusCh, _ := bus.Subscribe(ctx, ch.Status)
	eventsCh, _ := bus.Subscribe(ctx, ch.Events)

	eng := NewEngine(newTestSim(t, 0), bus, Config{TickRate: 50, SnapshotHz: 25, StartRunning: true})
	go func() { _ = eng.Run(ctx) }()
	waitForMessage(t, statusCh, 2*time.Second, "initial status")

	g := genome.FromGenes(1, []genome.Gene{{ID: 1, Payload: []byte{0x40}}})
	pool := &wire.PoolSpec{
		ID: "p1", OwnerID: "u1", Enabled: true, RatePerTick: 0,
		Zone:   wire.Zone{MinX: 0, MinY: 0, MaxX: 20, MaxY: 20},
		Genome: wire.EncodeStrand(&g),
	}
	_ = bus.Publish(ctx, ch.Commands, mustJSON(t, wire.Command{Type: "command", Cmd: wire.CmdAddPool, Pool: pool}))
	waitForMessage(t, statusCh, 2*time.Second, "add pool ack")
	_ = bus.Publish(ctx, ch.Commands, mustJSON(t, wire.Command{Type: "command", Cmd: wire.CmdSeedNow, PoolID: "p1", Count: 5}))
	waitForMessage(t, statusCh, 2*time.Second, "seed_now ack")

	// Look for birth events within a window.
	births := 0
	deadline := time.After(2 * time.Second)
	for births < 5 {
		select {
		case raw := <-eventsCh:
			var msg wire.EventsMsg
			if err := json.Unmarshal(raw, &msg); err != nil {
				t.Fatalf("events json: %v", err)
			}
			for _, e := range msg.Events {
				if e.K == "birth" && e.Owner == "u1" {
					births++
				}
			}
		case <-deadline:
			t.Fatalf("only saw %d/5 births", births)
		}
	}
}

func TestSampleSnapBoundsSize(t *testing.T) {
	e := &Engine{cfg: Config{SampleThreshold: 100}}
	cur := make([]wire.EntitySnap, 1000)
	for i := range cur {
		cur[i] = wire.EntitySnap{ID: string(rune('a' + i%26))}
	}
	got := e.sampleSnap(cur)
	if len(got) > 100 {
		t.Fatalf("sample %d exceeds threshold 100", len(got))
	}
	if len(got) < 90 {
		t.Fatalf("sample %d unexpectedly small", len(got))
	}
}

func drain(ch <-chan []byte) {
	for {
		select {
		case <-ch:
		default:
			return
		}
	}
}
