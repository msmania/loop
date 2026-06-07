package runtime

import (
	"context"
	"math"
	"time"

	"alife-engine/simulation"
	"alife-engine/wire"
)

// Config tunes the live engine loop.
type Config struct {
	WorldID          string
	TickRate         float64 // ticks per second
	SnapshotHz       float64 // position-frame publish rate (decoupled from TickRate)
	KeyframeEverySec float64 // how often to emit a full snapshot keyframe
	StartRunning     bool    // whether the world begins playing
	SampleThreshold  int     // above this living count, snapshots are sampled (0 = never)
}

// withDefaults fills zero fields with sane values.
func (c Config) withDefaults() Config {
	if c.WorldID == "" {
		c.WorldID = "main"
	}
	if c.TickRate <= 0 {
		c.TickRate = 10
	}
	if c.SnapshotHz <= 0 {
		c.SnapshotHz = 8
	}
	if c.KeyframeEverySec <= 0 {
		c.KeyframeEverySec = 5
	}
	if c.SampleThreshold < 0 {
		c.SampleThreshold = 0
	}
	return c
}

// Engine is the single-owner simulation server. Every field is touched only from
// Run's goroutine; other goroutines interact via the bus.
type Engine struct {
	sim *simulation.Simulation
	bus Bus
	ch  wire.Channels
	pub *Publisher
	cfg Config

	running  bool
	tickRate float64

	prevSnap          map[string]wire.EntitySnap
	snapshotEveryTick int
	keyframeEveryTick int
	tickCounter       int

	Logf func(format string, args ...any)
}

// NewEngine builds an engine around a seeded simulation and a bus.
func NewEngine(sim *simulation.Simulation, bus Bus, cfg Config) *Engine {
	cfg = cfg.withDefaults()
	e := &Engine{
		sim:      sim,
		bus:      bus,
		ch:       wire.ChannelsFor(cfg.WorldID),
		cfg:      cfg,
		running:  cfg.StartRunning,
		tickRate: cfg.TickRate,
		prevSnap: make(map[string]wire.EntitySnap),
		Logf:     func(string, ...any) {},
	}
	e.recomputeCadence()
	return e
}

func (e *Engine) recomputeCadence() {
	e.snapshotEveryTick = int(math.Round(e.tickRate / e.cfg.SnapshotHz))
	if e.snapshotEveryTick < 1 {
		e.snapshotEveryTick = 1
	}
	e.keyframeEveryTick = int(math.Round(e.tickRate * e.cfg.KeyframeEverySec))
	if e.keyframeEveryTick < 1 {
		e.keyframeEveryTick = 1
	}
}

func (e *Engine) interval() time.Duration {
	return time.Duration(float64(time.Second) / e.tickRate)
}

// Run drives the engine until ctx is cancelled. It owns all simulation state.
func (e *Engine) Run(ctx context.Context) error {
	e.pub = NewPublisher(ctx, e.bus, e.ch)

	cmds, err := e.bus.Subscribe(ctx, e.ch.Commands)
	if err != nil {
		return err
	}

	ticker := time.NewTicker(e.interval())
	defer ticker.Stop()

	// Heartbeat refreshes the status:state key (which has a TTL) even while
	// paused, so the API can distinguish "engine down" from "world paused".
	heartbeat := time.NewTicker(2 * time.Second)
	defer heartbeat.Stop()

	e.publishStatus("", true, "") // announce initial state

	for {
		select {
		case <-ctx.Done():
			return ctx.Err()
		case raw, ok := <-cmds:
			if !ok {
				return nil
			}
			if e.applyCommand(raw) {
				ticker.Reset(e.interval())
			}
		case <-heartbeat.C:
			e.publishStatus("", true, "")
		case <-ticker.C:
			if !e.running {
				continue
			}
			e.tick()
		}
	}
}

// tick advances the simulation one step and publishes telemetry.
func (e *Engine) tick() {
	stats, frame := e.sim.Step()
	e.tickCounter++

	e.pub.CurrentTick(stats.Tick)
	e.pub.Stats(e.statsMsg(stats))
	if len(frame.Events) > 0 {
		e.pub.Events(wire.EventsMsg{Type: "events", World: e.cfg.WorldID, Tick: stats.Tick, Events: frame.Events})
	}
	if e.tickCounter%e.snapshotEveryTick == 0 {
		e.publishSnapshot(stats.Tick)
	}
}

func (e *Engine) statsMsg(s simulation.Stats) wire.StatsMsg {
	return wire.StatsMsg{
		Type:       "stats",
		World:      e.cfg.WorldID,
		Tick:       s.Tick,
		Alive:      s.Alive,
		Births:     s.Births,
		Deaths:     s.Deaths,
		Infected:   s.Infected,
		Recovered:  s.Recovered,
		MeanEnergy: s.MeanEnergy,
		MaxGen:     s.MaxGen,
		DietCounts: s.DietCounts,
		Pools:      e.sim.PoolLiveCounts(),
	}
}

// publishSnapshot emits a delta frame, or a full keyframe on the keyframe cadence
// (and whenever the previous frame is empty, e.g. right after a reset/start).
func (e *Engine) publishSnapshot(tick int) {
	cur := e.sim.BuildSnapshot()

	// Above the sample threshold the population is too large to stream in full;
	// send a bounded stratified sample as a (sampled) keyframe. Stats remain
	// exact via Count. Delta tracking is disabled while sampling.
	if e.cfg.SampleThreshold > 0 && len(cur) > e.cfg.SampleThreshold {
		sampled := e.sampleSnap(cur)
		e.prevSnap = make(map[string]wire.EntitySnap) // force a full resync when population drops
		e.pub.Snapshot(wire.SnapshotMsg{
			Type: "snapshot", World: e.cfg.WorldID, Tick: tick,
			Full: true, Sampled: true, Count: len(cur), Entities: sampled,
		})
		return
	}

	full := e.tickCounter%e.keyframeEveryTick == 0 || len(e.prevSnap) == 0

	if full {
		e.pub.Snapshot(wire.SnapshotMsg{
			Type: "snapshot", World: e.cfg.WorldID, Tick: tick,
			Full: true, Count: len(cur), Entities: cur,
		})
		e.prevSnap = indexSnap(cur)
		return
	}

	curIdx := indexSnap(cur)
	changed := make([]wire.EntitySnap, 0, 64)
	for id, s := range curIdx {
		if prev, ok := e.prevSnap[id]; !ok || snapChanged(prev, s) {
			changed = append(changed, s)
		}
	}
	var removed []string
	for id := range e.prevSnap {
		if _, ok := curIdx[id]; !ok {
			removed = append(removed, id)
		}
	}
	e.prevSnap = curIdx
	e.pub.Snapshot(wire.SnapshotMsg{
		Type: "snapshot", World: e.cfg.WorldID, Tick: tick,
		Full: false, Count: len(cur), Entities: changed, Removed: removed,
	})
}

// applyCommand mutates engine/sim state from a command. It returns true when the
// tick interval changed and the ticker must be reset.
func (e *Engine) applyCommand(raw []byte) (resetTicker bool) {
	cmd, ok := parseCommand(raw)
	if !ok {
		return false
	}
	var errStr string
	switch cmd.Cmd {
	case wire.CmdPlay:
		e.running = true
	case wire.CmdPause:
		e.running = false
	case wire.CmdSetSpeed:
		if cmd.TickRate > 0 {
			e.tickRate = clampRate(cmd.TickRate)
			e.recomputeCadence()
			resetTicker = true
		} else {
			errStr = "tick_rate must be > 0"
		}
	case wire.CmdReset:
		e.sim.Reset()
		e.prevSnap = make(map[string]wire.EntitySnap)
	case wire.CmdAddPool, wire.CmdUpdatePool:
		if cmd.Pool == nil {
			errStr = "missing pool spec"
		} else if err := e.sim.UpsertPool(*cmd.Pool); err != nil {
			errStr = err.Error()
		}
	case wire.CmdRemovePool:
		e.sim.RemovePool(cmd.PoolID)
	case wire.CmdSeedNow:
		e.sim.SeedNow(cmd.PoolID, cmd.Count)
	default:
		errStr = "unknown command: " + cmd.Cmd
	}
	e.publishStatus(cmd.ID, errStr == "", errStr)
	return resetTicker
}

func (e *Engine) publishStatus(ack string, ok bool, errStr string) {
	e.pub.Status(wire.StatusMsg{
		Type:        "status",
		World:       e.cfg.WorldID,
		Running:     e.running,
		TickRate:    e.tickRate,
		Tick:        e.sim.CurrentTick(),
		EntityCount: e.sim.EntityCount(),
		Ack:         ack,
		OK:          ok,
		Error:       errStr,
	})
}

// sampleSnap returns a stratified sample of at most SampleThreshold entities,
// rotating the starting offset each tick so coverage drifts over time.
func (e *Engine) sampleSnap(cur []wire.EntitySnap) []wire.EntitySnap {
	n := e.cfg.SampleThreshold
	if n <= 0 || len(cur) <= n {
		return cur
	}
	stride := len(cur) / n
	if stride < 1 {
		stride = 1
	}
	start := e.tickCounter % stride
	out := make([]wire.EntitySnap, 0, n)
	for i := start; i < len(cur) && len(out) < n; i += stride {
		out = append(out, cur[i])
	}
	return out
}

func indexSnap(snaps []wire.EntitySnap) map[string]wire.EntitySnap {
	m := make(map[string]wire.EntitySnap, len(snaps))
	for _, s := range snaps {
		m[s.ID] = s
	}
	return m
}

// snapChanged reports whether a rendered entity moved or changed visible state.
func snapChanged(a, b wire.EntitySnap) bool {
	const eps = 1e-3
	return math.Abs(a.X-b.X) > eps || math.Abs(a.Y-b.Y) > eps ||
		math.Abs(a.E-b.E) > 1e-2 || a.Inf != b.Inf || a.G != b.G
}

func clampRate(r float64) float64 {
	if r < 0.1 {
		return 0.1
	}
	if r > 240 {
		return 240
	}
	return r
}
