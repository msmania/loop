package world

import (
	"bytes"
	"fmt"
	"os"
	"regexp"

	"go.yaml.in/yaml/v3"
)

// Config describes a field. A field file only needs the values that differ
// from Default.
type Config struct {
	Name       string  `yaml:"name" json:"name"`
	Width      float64 `yaml:"width" json:"width"`
	Height     float64 `yaml:"height" json:"height"`
	Population int     `yaml:"population" json:"population"` // entities at the start
	SpawnZone  Zone    `yaml:"spawn_zone" json:"spawn_zone"`

	Food struct {
		Max     int     `yaml:"max" json:"max"`           // no more food grows above this
		PerTick float64 `yaml:"per_tick" json:"per_tick"` // how many items grow each tick
		Energy  float64 `yaml:"energy" json:"energy"`     // energy in one item
		Patches []Zone  `yaml:"patches" json:"patches"`   // where food grows; everywhere if empty
	} `yaml:"food" json:"food"`

	// Energy an entity spends each tick.
	Cost struct {
		Base   float64 `yaml:"base" json:"base"`
		Size   float64 `yaml:"size" json:"size"`     // times size squared
		Vision float64 `yaml:"vision" json:"vision"` // times vision
		Move   float64 `yaml:"move" json:"move"`     // times size times distance squared
	} `yaml:"cost" json:"cost"`

	Life struct {
		Capacity float64 `yaml:"capacity" json:"capacity"` // most energy it can hold, times size
		MaxAge   int     `yaml:"max_age" json:"max_age"`
	} `yaml:"life" json:"life"`

	Mating struct {
		Age      int     `yaml:"age" json:"age"`           // youngest age to mate
		Cooldown int     `yaml:"cooldown" json:"cooldown"` // ticks between matings
		Share    float64 `yaml:"share" json:"share"`       // part of its energy each parent gives the child
	} `yaml:"mating" json:"mating"`

	Fight struct {
		Damage float64 `yaml:"damage" json:"damage"` // energy the loser loses, times the winner's size
		Gain   float64 `yaml:"gain" json:"gain"`     // part of that the attacker eats if it wins
	} `yaml:"fight" json:"fight"`
}

// Zone is a circle.
type Zone struct {
	X float64 `yaml:"x" json:"x"`
	Y float64 `yaml:"y" json:"y"`
	R float64 `yaml:"r" json:"r"`
}

// Default returns the settings a field file starts from.
func Default() Config {
	c := Config{Name: "default", Width: 200, Height: 200, Population: 200, SpawnZone: Zone{100, 100, 60}}
	c.Food.Max = 600
	c.Food.PerTick = 4
	c.Food.Energy = 20
	c.Cost.Base = 0.05
	c.Cost.Size = 0.1
	c.Cost.Vision = 0.005
	c.Cost.Move = 0.05
	c.Life.Capacity = 100
	c.Life.MaxAge = 2000
	c.Mating.Age = 100
	c.Mating.Cooldown = 50
	c.Mating.Share = 0.3
	c.Fight.Damage = 20
	c.Fight.Gain = 0.6
	return c
}

// Setting describes one number in a Config. The page builds its form from these.
type Setting struct {
	Key     string  `json:"key"` // as in a field file; the dot separates a section
	Min     float64 `json:"min"`
	Max     float64 `json:"max"`
	Integer bool    `json:"integer"`
	Help    string  `json:"help"`

	value func(*Config) float64
}

// Settings lists every number in a Config except zones. The limits keep a field
// from taking all the memory or time of the server it shares with others.
var Settings = []Setting{
	{"width", 10, 1000, false, "", func(c *Config) float64 { return c.Width }},
	{"height", 10, 1000, false, "", func(c *Config) float64 { return c.Height }},
	{"population", 0, MaxAlive, true, "entities at the start", func(c *Config) float64 { return float64(c.Population) }},

	{"food.max", 0, 5000, true, "no more food grows above this", func(c *Config) float64 { return float64(c.Food.Max) }},
	{"food.per_tick", 0, 1000, false, "how many items grow each tick", func(c *Config) float64 { return c.Food.PerTick }},
	{"food.energy", 0, 10000, false, "energy in one item", func(c *Config) float64 { return c.Food.Energy }},

	{"cost.base", 0, 1000, false, "energy for being alive, each tick", func(c *Config) float64 { return c.Cost.Base }},
	{"cost.size", 0, 1000, false, "times size squared", func(c *Config) float64 { return c.Cost.Size }},
	{"cost.vision", 0, 1000, false, "times vision", func(c *Config) float64 { return c.Cost.Vision }},
	{"cost.move", 0, 1000, false, "times size times distance squared", func(c *Config) float64 { return c.Cost.Move }},

	{"life.capacity", 1, 10000, false, "most energy an entity can hold, times its size", func(c *Config) float64 { return c.Life.Capacity }},
	{"life.max_age", 1, 1e6, true, "ticks until it dies of old age", func(c *Config) float64 { return float64(c.Life.MaxAge) }},

	{"mating.age", 0, 1e6, true, "youngest age to mate, in ticks", func(c *Config) float64 { return float64(c.Mating.Age) }},
	{"mating.cooldown", 0, 1e6, true, "ticks between matings", func(c *Config) float64 { return float64(c.Mating.Cooldown) }},
	{"mating.share", 0, 0.99, false, "part of its energy each parent gives the child", func(c *Config) float64 { return c.Mating.Share }},

	{"fight.damage", 0, 10000, false, "energy the loser loses, times the winner's size", func(c *Config) float64 { return c.Fight.Damage }},
	{"fight.gain", 0, 1, false, "part of the damage the attacker eats if it wins", func(c *Config) float64 { return c.Fight.Gain }},
}

const maxPatches = 100

// Load reads a field file.
func Load(path string) (Config, error) {
	c := Default()
	data, err := os.ReadFile(path)
	if err != nil {
		return c, err
	}
	dec := yaml.NewDecoder(bytes.NewReader(data))
	dec.KnownFields(true) // a typo is an error, not a silent default
	if err := dec.Decode(&c); err != nil {
		return c, fmt.Errorf("%s: %w", path, err)
	}
	if err := c.Validate(); err != nil {
		return c, fmt.Errorf("%s: %w", path, err)
	}
	return c, nil
}

// Save writes a field file that Load can read.
func (c Config) Save(path string) error {
	data, err := yaml.Marshal(c)
	if err != nil {
		return err
	}
	return WriteFile(path, data)
}

// WriteFile replaces a file. A crash leaves the old file or the new one, never
// half of it.
func WriteFile(path string, data []byte) error {
	tmp := path + ".tmp"
	if err := os.WriteFile(tmp, data, 0o644); err != nil {
		return err
	}
	return os.Rename(tmp, path)
}

// Names are part of addresses and file names.
var validName = regexp.MustCompile(`^[a-z0-9-]{1,40}$`)

// Validate reports the first thing that makes a field impossible to run.
func (c Config) Validate() error {
	if !validName.MatchString(c.Name) {
		return fmt.Errorf("name %q must be 1 to 40 lowercase letters, digits and dashes", c.Name)
	}
	for _, s := range Settings {
		// Written so that NaN, which YAML allows, fails too.
		if v := s.value(&c); !(v >= s.Min && v <= s.Max) {
			return fmt.Errorf("%s must be between %v and %v", s.Key, s.Min, s.Max)
		}
	}
	if len(c.Food.Patches) > maxPatches {
		return fmt.Errorf("more than %d food patches", maxPatches)
	}
	if err := c.checkZone("spawn_zone", c.SpawnZone); err != nil {
		return err
	}
	for i, z := range c.Food.Patches {
		if err := c.checkZone(fmt.Sprintf("food patch %d", i+1), z); err != nil {
			return err
		}
	}
	return nil
}

func (c Config) checkZone(name string, z Zone) error {
	if z.R >= 0 && z.X-z.R >= 0 && z.Y-z.R >= 0 && z.X+z.R <= c.Width && z.Y+z.R <= c.Height {
		return nil
	}
	return fmt.Errorf("%s (x %v, y %v, r %v) is not inside the field", name, z.X, z.Y, z.R)
}
