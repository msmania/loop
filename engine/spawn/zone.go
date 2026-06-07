package spawn

import (
	"math/rand"

	"alife-engine/wire"
)

// clampZone constrains a zone to the world bounds and guarantees Min <= Max so
// sampling always yields an in-world point.
func clampZone(z wire.Zone, worldW, worldH float64) wire.Zone {
	if z.MaxX < z.MinX {
		z.MinX, z.MaxX = z.MaxX, z.MinX
	}
	if z.MaxY < z.MinY {
		z.MinY, z.MaxY = z.MaxY, z.MinY
	}
	z.MinX = clamp(z.MinX, 0, worldW)
	z.MaxX = clamp(z.MaxX, 0, worldW)
	z.MinY = clamp(z.MinY, 0, worldH)
	z.MaxY = clamp(z.MaxY, 0, worldH)
	return z
}

// sampleZone returns a uniformly random point inside the (already clamped) zone.
func sampleZone(z wire.Zone, rng *rand.Rand) (x, y float64) {
	x = z.MinX + rng.Float64()*(z.MaxX-z.MinX)
	y = z.MinY + rng.Float64()*(z.MaxY-z.MinY)
	return x, y
}

func clamp(v, lo, hi float64) float64 {
	if v < lo {
		return lo
	}
	if v > hi {
		return hi
	}
	return v
}
