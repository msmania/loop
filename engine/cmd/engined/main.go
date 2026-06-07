// Command engined runs the artificial-life engine as a long-lived server: it
// drives the simulation in real time, consumes control/spawn commands from
// Redis, and publishes world telemetry for the API/frontend to stream.
package main

import (
	"context"
	"flag"
	"log"
	"os"
	"os/signal"
	"path/filepath"
	"syscall"

	"alife-engine/disease"
	"alife-engine/genome"
	"alife-engine/runtime"
	"alife-engine/simulation"

	"gopkg.in/yaml.v3"
)

// worldConfig is the runtime/server configuration (config/world.yaml).
type worldConfig struct {
	WorldID          string  `yaml:"world_id"`
	TickRate         float64 `yaml:"tick_rate"`
	SnapshotHz       float64 `yaml:"snapshot_hz"`
	KeyframeEverySec float64 `yaml:"keyframe_every_sec"`
	StartRunning     bool    `yaml:"start_running"`
	SampleThreshold  int     `yaml:"sample_threshold"`
}

func loadWorldConfig(path string) worldConfig {
	wc := worldConfig{WorldID: "main", TickRate: 10, SnapshotHz: 8, KeyframeEverySec: 5, StartRunning: true, SampleThreshold: 1500}
	data, err := os.ReadFile(path)
	if err != nil {
		log.Printf("world config %s not found, using defaults: %v", path, err)
		return wc
	}
	if err := yaml.Unmarshal(data, &wc); err != nil {
		log.Printf("world config parse error, using defaults: %v", err)
	}
	return wc
}

func main() {
	configDir := flag.String("config", "config", "directory with traits.yaml, diseases.yaml, rules.yaml, world.yaml")
	seed := flag.Int64("seed", -1, "override RNG seed from rules.yaml (-1 keeps file value)")
	flag.Parse()

	traits, err := genome.LoadTraitRegistry(filepath.Join(*configDir, "traits.yaml"))
	if err != nil {
		log.Fatalf("load traits: %v", err)
	}
	pathogens, err := disease.LoadRegistry(filepath.Join(*configDir, "diseases.yaml"))
	if err != nil {
		log.Fatalf("load diseases: %v", err)
	}
	rules, err := simulation.LoadRules(filepath.Join(*configDir, "rules.yaml"))
	if err != nil {
		log.Fatalf("load rules: %v", err)
	}
	if *seed >= 0 {
		rules.Seed = *seed
	}
	wc := loadWorldConfig(filepath.Join(*configDir, "world.yaml"))

	redisURL := os.Getenv("REDIS_URL")
	if redisURL == "" {
		redisURL = "redis://localhost:6379"
	}
	bus, err := runtime.NewRedisBus(redisURL)
	if err != nil {
		log.Fatalf("connect redis: %v", err)
	}
	defer bus.Close()

	sim := simulation.New(rules, traits, pathogens)
	sim.Logf = log.Printf
	sim.Seed()
	log.Printf("seeded %d entities; world=%s tick_rate=%.1f snapshot_hz=%.1f",
		sim.Pop.AliveCount(), wc.WorldID, wc.TickRate, wc.SnapshotHz)

	eng := runtime.NewEngine(sim, bus, runtime.Config{
		WorldID:          wc.WorldID,
		TickRate:         wc.TickRate,
		SnapshotHz:       wc.SnapshotHz,
		KeyframeEverySec: wc.KeyframeEverySec,
		StartRunning:     wc.StartRunning,
		SampleThreshold:  wc.SampleThreshold,
	})
	eng.Logf = log.Printf

	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()

	log.Printf("engine running on %s (channels namespaced engine:world:%s:*)", redisURL, wc.WorldID)
	if err := eng.Run(ctx); err != nil && err != context.Canceled {
		log.Fatalf("engine stopped: %v", err)
	}
	log.Printf("engine shut down cleanly")
}
