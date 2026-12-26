package world

import (
	"bytes"
	"errors"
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
	Population int     `yaml:"population" json:"-"` // entities at the start
	SpawnZone  Zone    `yaml:"spawn_zone" json:"spawnZone"`

	Food struct {
		Max     int     `yaml:"max"`      // no more food grows above this
		PerTick float64 `yaml:"per_tick"` // how many items grow each tick
		Energy  float64 `yaml:"energy"`   // energy in one item
		Patches []Zone  `yaml:"patches"`  // where food grows; everywhere if empty
	} `yaml:"food" json:"-"`

	// Energy an entity spends each tick.
	Cost struct {
		Base   float64 `yaml:"base"`
		Size   float64 `yaml:"size"`   // times size squared
		Vision float64 `yaml:"vision"` // times vision
		Move   float64 `yaml:"move"`   // times size times distance squared
	} `yaml:"cost" json:"-"`

	Life struct {
		Capacity float64 `yaml:"capacity"` // most energy it can hold, times size
		MaxAge   int     `yaml:"max_age"`
	} `yaml:"life" json:"-"`

	Mating struct {
		Age      int     `yaml:"age"`      // youngest age to mate
		Cooldown int     `yaml:"cooldown"` // ticks between matings
		Share    float64 `yaml:"share"`    // part of its energy each parent gives the child
	} `yaml:"mating" json:"-"`

	Fight struct {
		Damage float64 `yaml:"damage"` // energy the loser loses, times the winner's size
		Gain   float64 `yaml:"gain"`   // part of that the attacker eats if it wins
	} `yaml:"fight" json:"-"`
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
	if err := c.validate(); err != nil {
		return c, fmt.Errorf("%s: %w", path, err)
	}
	return c, nil
}

// Names are part of addresses.
var validName = regexp.MustCompile(`^[a-z0-9-]+$`)

func (c Config) validate() error {
	if !validName.MatchString(c.Name) {
		return fmt.Errorf("name %q must be lowercase letters, digits and dashes", c.Name)
	}
	if !(c.Width > 0 && c.Height > 0) {
		return errors.New("width and height must be positive")
	}
	if !(c.Life.Capacity > 0) {
		return errors.New("life.capacity must be positive")
	}
	if c.Mating.Share < 0 || c.Mating.Share >= 1 {
		return errors.New("mating.share must be at least 0 and below 1")
	}
	for _, z := range append([]Zone{c.SpawnZone}, c.Food.Patches...) {
		if z.R < 0 || z.X-z.R < 0 || z.Y-z.R < 0 || z.X+z.R > c.Width || z.Y+z.R > c.Height {
			return fmt.Errorf("zone %+v is not inside the field", z)
		}
	}
	return nil
}
