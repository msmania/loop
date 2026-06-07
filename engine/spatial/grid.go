package spatial

import "math"

// Grid is a uniform spatial hash over a 2D world used for neighbor queries. It
// stores opaque integer IDs (typically entity IDs or slice indices) keyed by
// cell, and is rebuilt each tick.
type Grid struct {
	cellSize      float64
	width, height float64
	cols, rows    int
	cells         map[int][]point
}

type point struct {
	id   int
	x, y float64
}

// NewGrid creates a grid covering [0,width]×[0,height] with square cells of the
// given size.
func NewGrid(width, height, cellSize float64) *Grid {
	if cellSize <= 0 {
		cellSize = 1
	}
	g := &Grid{
		cellSize: cellSize,
		width:    width,
		height:   height,
		cols:     int(math.Ceil(width/cellSize)) + 1,
		rows:     int(math.Ceil(height/cellSize)) + 1,
		cells:    make(map[int][]point),
	}
	return g
}

// Width returns the world width.
func (g *Grid) Width() float64 { return g.width }

// Height returns the world height.
func (g *Grid) Height() float64 { return g.height }

func (g *Grid) cellCoords(x, y float64) (int, int) {
	cx := int(x / g.cellSize)
	cy := int(y / g.cellSize)
	if cx < 0 {
		cx = 0
	}
	if cy < 0 {
		cy = 0
	}
	if cx >= g.cols {
		cx = g.cols - 1
	}
	if cy >= g.rows {
		cy = g.rows - 1
	}
	return cx, cy
}

func (g *Grid) key(cx, cy int) int { return cy*g.cols + cx }

// Clear removes all points, retaining allocated cell slices for reuse.
func (g *Grid) Clear() {
	for k := range g.cells {
		g.cells[k] = g.cells[k][:0]
	}
}

// Insert adds a point with the given id at (x,y).
func (g *Grid) Insert(id int, x, y float64) {
	cx, cy := g.cellCoords(x, y)
	k := g.key(cx, cy)
	g.cells[k] = append(g.cells[k], point{id: id, x: x, y: y})
}

// Neighbors returns the IDs of all points within radius of (x,y), excluding the
// point whose id equals excludeID (pass a negative value to exclude nothing).
func (g *Grid) Neighbors(x, y, radius float64, excludeID int) []int {
	var out []int
	g.eachNeighbor(x, y, radius, excludeID, func(id int, _ float64) {
		out = append(out, id)
	})
	return out
}

// NeighborsWithDist invokes fn for each neighbor within radius, passing the id
// and the Euclidean distance.
func (g *Grid) NeighborsWithDist(x, y, radius float64, excludeID int, fn func(id int, dist float64)) {
	g.eachNeighbor(x, y, radius, excludeID, fn)
}

func (g *Grid) eachNeighbor(x, y, radius float64, excludeID int, fn func(id int, dist float64)) {
	if radius < 0 {
		return
	}
	r2 := radius * radius
	minCx, minCy := g.cellCoords(x-radius, y-radius)
	maxCx, maxCy := g.cellCoords(x+radius, y+radius)
	for cy := minCy; cy <= maxCy; cy++ {
		for cx := minCx; cx <= maxCx; cx++ {
			for _, p := range g.cells[g.key(cx, cy)] {
				if p.id == excludeID {
					continue
				}
				dx := p.x - x
				dy := p.y - y
				d2 := dx*dx + dy*dy
				if d2 <= r2 {
					fn(p.id, math.Sqrt(d2))
				}
			}
		}
	}
}
