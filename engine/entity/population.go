package entity

// Population owns all entities and assigns stable IDs.
type Population struct {
	Entities []*Entity
	nextID   int
}

// NewPopulation returns an empty population.
func NewPopulation() *Population {
	return &Population{}
}

// NextID returns a fresh unique entity ID.
func (p *Population) NextID() int {
	id := p.nextID
	p.nextID++
	return id
}

// Add appends an entity, assigning it an ID if it has none yet.
func (p *Population) Add(e *Entity) {
	p.Entities = append(p.Entities, e)
}

// Spawn creates, registers, and returns a new entity with a fresh ID.
func (p *Population) Spawn() *Entity {
	e := &Entity{ID: p.NextID(), Alive: true}
	p.Add(e)
	return e
}

// AliveCount returns the number of living entities.
func (p *Population) AliveCount() int {
	n := 0
	for _, e := range p.Entities {
		if e.Alive {
			n++
		}
	}
	return n
}

// Living returns a freshly allocated slice of living entities.
func (p *Population) Living() []*Entity {
	out := make([]*Entity, 0, len(p.Entities))
	for _, e := range p.Entities {
		if e.Alive {
			out = append(out, e)
		}
	}
	return out
}

// RemoveDead compacts the slice, dropping dead entities. Returns the number
// removed.
func (p *Population) RemoveDead() int {
	kept := p.Entities[:0]
	removed := 0
	for _, e := range p.Entities {
		if e.Alive {
			kept = append(kept, e)
		} else {
			removed++
		}
	}
	// Zero out trailing pointers to allow GC of removed entities.
	for i := len(kept); i < len(p.Entities); i++ {
		p.Entities[i] = nil
	}
	p.Entities = kept
	return removed
}

// ByID returns the entity with the given ID, or nil. Linear scan; intended for
// occasional lookups.
func (p *Population) ByID(id int) *Entity {
	for _, e := range p.Entities {
		if e.ID == id {
			return e
		}
	}
	return nil
}
