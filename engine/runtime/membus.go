package runtime

import (
	"context"
	"sync"
)

// MemBus is an in-memory Bus for tests. It is goroutine-safe and supports
// multiple subscribers per channel.
type MemBus struct {
	mu     sync.Mutex
	subs   map[string][]chan []byte
	values map[string][]byte
}

// NewMemBus returns an empty in-memory bus.
func NewMemBus() *MemBus {
	return &MemBus{subs: make(map[string][]chan []byte), values: make(map[string][]byte)}
}

// Publish delivers payload to every current subscriber of channel.
func (m *MemBus) Publish(_ context.Context, channel string, payload []byte) error {
	m.mu.Lock()
	targets := append([]chan []byte(nil), m.subs[channel]...)
	m.mu.Unlock()
	cp := append([]byte(nil), payload...)
	for _, ch := range targets {
		select {
		case ch <- cp:
		default: // drop for slow subscribers, matching lossy pub/sub semantics
		}
	}
	return nil
}

// Subscribe registers a new subscriber channel for channel.
func (m *MemBus) Subscribe(ctx context.Context, channel string) (<-chan []byte, error) {
	ch := make(chan []byte, 256)
	m.mu.Lock()
	m.subs[channel] = append(m.subs[channel], ch)
	m.mu.Unlock()
	go func() {
		<-ctx.Done()
		m.mu.Lock()
		defer m.mu.Unlock()
		cur := m.subs[channel]
		for i, c := range cur {
			if c == ch {
				m.subs[channel] = append(cur[:i], cur[i+1:]...)
				break
			}
		}
		close(ch)
	}()
	return ch, nil
}

// Set stores a key (TTL ignored in memory).
func (m *MemBus) Set(_ context.Context, key string, value []byte, _ int) error {
	m.mu.Lock()
	m.values[key] = append([]byte(nil), value...)
	m.mu.Unlock()
	return nil
}

// Get returns a stored key's value (test helper, not part of Bus).
func (m *MemBus) Get(key string) []byte {
	m.mu.Lock()
	defer m.mu.Unlock()
	return m.values[key]
}

// Close is a no-op for the in-memory bus.
func (m *MemBus) Close() error { return nil }
