package world

import (
	"math"
	"slices"

	"github.com/msmania/loop/genome"
)

const (
	reach      = 0.5 // how far an entity can touch beyond its own size
	sizeMargin = 1.1 // how much larger one must be to count as larger
	wanderTurn = 0.3 // how sharply a wandering entity turns, in radians
	wanderPace = 0.5 // part of its speed a wandering entity uses
)

// Step advances the field by one tick.
func (w *World) Step() {
	w.Tick++

	for w.foodDue += w.Config.Food.PerTick; w.foodDue >= 1; w.foodDue-- {
		if len(w.Food) < w.Config.Food.Max {
			w.growFood()
		}
	}

	w.foodGrid.clear()
	for i, f := range w.Food {
		w.foodGrid.add(i, f.X, f.Y)
	}
	w.entityGrid.clear()
	for i, e := range w.Entities {
		w.entityGrid.add(i, e.X, e.Y)
	}

	for _, e := range w.Entities {
		if !e.dead {
			w.live(e)
		}
	}

	w.Food = slices.DeleteFunc(w.Food, func(f Food) bool { return f.eaten })
	w.Entities = slices.DeleteFunc(w.Entities, func(e *Entity) bool { return e.dead })
	w.Entities = append(w.Entities, w.newborn...)
	w.newborn = w.newborn[:0]
}

// live runs one tick of one entity: decide, move, act, pay for it.
func (w *World) live(e *Entity) {
	d := w.decide(e)
	e.Action = d.action
	moved := w.move(e, d)

	if d.action != Wander && d.action != Flee && math.Hypot(d.x-e.X, d.y-e.Y) <= reach+e.Traits[genome.Size] {
		switch d.action {
		case Eat:
			w.Food[d.food].eaten = true
			w.feed(e, w.Config.Food.Energy*e.Traits[genome.Digestion])
		case Mate:
			w.mate(e, d.other)
		case Hunt:
			w.fight(e, d.other)
		}
	}
	if e.dead {
		return
	}

	c := w.Config.Cost
	size := e.Traits[genome.Size]
	rest := c.Base + c.Size*size*size + c.Vision*e.Traits[genome.Vision]
	e.Energy -= rest/e.Traits[genome.Metabolism] + c.Move*size*moved*moved
	e.Age++
	e.cooldown = max(e.cooldown-1, 0)
	if e.Energy <= 0 {
		w.kill(e, Starved, 0)
	} else if e.Age >= w.Config.Life.MaxAge {
		w.kill(e, OldAge, 0)
	}
}

// decision is what an entity wants to do, and to what.
type decision struct {
	action Action
	urge   float64
	x, y   float64 // position of the target
	food   int     // index of the target, for Eat
	other  *Entity // the target, for Mate, Hunt and Flee
}

// decide is the brain. Everything the entity sees gives it an urge, which is a
// trait times how close the thing is. The strongest urge wins.
func (w *World) decide(e *Entity) decision {
	var best decision // Wander, if nothing in sight matters
	t := &e.Traits
	hunger := 1 - e.Energy/w.Capacity(e)
	ready := w.ready(e)

	consider := func(a Action, weight, x, y float64, food int, other *Entity) {
		closeness := 1 - math.Hypot(x-e.X, y-e.Y)/t[genome.Vision]
		if urge := weight * closeness; closeness > 0 && urge > best.urge {
			best = decision{a, urge, x, y, food, other}
		}
	}

	w.foodGrid.near(e.X, e.Y, t[genome.Vision], func(i int) {
		if f := &w.Food[i]; !f.eaten {
			consider(Eat, t[genome.FoodPull]*hunger, f.X, f.Y, i, nil)
		}
	})
	w.entityGrid.near(e.X, e.Y, t[genome.Vision], func(i int) {
		o := w.Entities[i]
		if o == e || o.dead {
			return
		}
		if ready && w.ready(o) {
			consider(Mate, t[genome.MatePull], o.X, o.Y, 0, o)
		}
		if t[genome.Size] > o.Traits[genome.Size]*sizeMargin {
			consider(Hunt, t[genome.Aggression]*hunger, o.X, o.Y, 0, o)
		}
		if o.Traits[genome.Size] > t[genome.Size]*sizeMargin {
			consider(Flee, t[genome.Fear], o.X, o.Y, 0, o)
		}
	})
	return best
}

// move takes one step for the decision and returns the distance.
func (w *World) move(e *Entity, d decision) float64 {
	dist := e.Traits[genome.Speed]
	switch d.action {
	case Wander:
		e.Heading += (w.rng.Float64()*2 - 1) * wanderTurn
		dist *= wanderPace
	case Flee:
		e.Heading = math.Atan2(e.Y-d.y, e.X-d.x)
	default:
		e.Heading = math.Atan2(d.y-e.Y, d.x-e.X)
		dist = min(dist, math.Hypot(d.x-e.X, d.y-e.Y))
	}
	x, y := e.X+math.Cos(e.Heading)*dist, e.Y+math.Sin(e.Heading)*dist
	e.X, e.Y = min(max(x, 0), w.Config.Width), min(max(y, 0), w.Config.Height)
	if x != e.X || y != e.Y { // hit a wall: turn towards the middle
		e.Heading = math.Atan2(w.Config.Height/2-e.Y, w.Config.Width/2-e.X)
	}
	return dist
}

func (w *World) feed(e *Entity, energy float64) {
	e.Energy = min(e.Energy+energy, w.Capacity(e))
}

func (w *World) ready(e *Entity) bool {
	return e.Age >= w.Config.Mating.Age && e.cooldown == 0 &&
		e.Energy >= e.Traits[genome.MateEnergy]*w.Capacity(e)
}

// mate makes one child. Its energy comes from its parents, so none is created.
func (w *World) mate(a, b *Entity) {
	if len(w.Entities)+len(w.newborn) >= MaxAlive {
		return
	}
	child := &Entity{
		Parents:    [2]int{a.ID, b.ID},
		Generation: max(a.Generation, b.Generation) + 1,
		Genome:     genome.Genome{a.Genome.Gamete(w.rng, !w.NoMutate), b.Genome.Gamete(w.rng, !w.NoMutate)},
		X:          (a.X + b.X) / 2,
		Y:          (a.Y + b.Y) / 2,
	}
	w.enter(child)
	for _, p := range []*Entity{a, b} {
		gift := p.Energy * w.Config.Mating.Share
		p.Energy -= gift
		w.feed(child, gift)
		p.cooldown = w.Config.Mating.Cooldown
		p.Children++
	}
	w.newborn = append(w.newborn, child)
	w.Births++
	w.emit(Event{Kind: "birth", ID: child.ID, Other: a.ID})
}

// fight resolves one attack. The larger and better fed one is likely to win,
// but an attack can fail and hurt the attacker.
func (w *World) fight(attacker, victim *Entity) {
	winner, loser := attacker, victim
	pa, pv := w.power(attacker), w.power(victim)
	if w.rng.Float64()*(pa+pv) >= pa {
		winner, loser = victim, attacker
	}
	damage := min(w.Config.Fight.Damage*winner.Traits[genome.Size], loser.Energy)
	loser.Energy -= damage
	if winner == attacker {
		w.feed(attacker, damage*w.Config.Fight.Gain)
	}
	w.emit(Event{Kind: "fight", ID: winner.ID, Other: loser.ID})
	if loser.Energy <= 0 {
		w.kill(loser, Killed, winner.ID)
	}
}

func (w *World) power(e *Entity) float64 {
	return e.Traits[genome.Size] * (1 + e.Energy/w.Capacity(e))
}
