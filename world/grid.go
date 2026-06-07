package world

import "math"

const cellSize = 10

// grid finds things near a point without looking at the whole field.
type grid struct {
	cols, rows int
	cells      [][]int
}

func newGrid(width, height float64) *grid {
	g := &grid{cols: int(width/cellSize) + 1, rows: int(height/cellSize) + 1}
	g.cells = make([][]int, g.cols*g.rows)
	return g
}

func (g *grid) clear() {
	for i := range g.cells {
		g.cells[i] = g.cells[i][:0]
	}
}

func (g *grid) add(index int, x, y float64) {
	c := int(y/cellSize)*g.cols + int(x/cellSize)
	g.cells[c] = append(g.cells[c], index)
}

// near calls fn for every index in the cells that touch the circle. Some may
// be a little outside it, so fn must check the distance.
func (g *grid) near(x, y, r float64, fn func(index int)) {
	x0, x1 := cellRange(x, r, g.cols)
	y0, y1 := cellRange(y, r, g.rows)
	for cy := y0; cy <= y1; cy++ {
		for cx := x0; cx <= x1; cx++ {
			for _, i := range g.cells[cy*g.cols+cx] {
				fn(i)
			}
		}
	}
}

func cellRange(v, r float64, n int) (int, int) {
	return max(int(math.Floor((v-r)/cellSize)), 0), min(int((v+r)/cellSize), n-1)
}
