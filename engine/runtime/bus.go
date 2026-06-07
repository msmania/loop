// Package runtime turns the simulation into a long-running, command-driven server
// that publishes telemetry over a message bus (Redis in production, in-memory in
// tests). All simulation state lives behind a single goroutine (the loop); the
// bus is the only thing other goroutines touch.
package runtime

import (
	"context"
	"time"

	"github.com/redis/go-redis/v9"
)

// Bus is the minimal pub/sub + key-value surface the engine needs. It abstracts
// Redis so the loop can be unit-tested against an in-memory implementation.
type Bus interface {
	// Publish sends payload to a channel.
	Publish(ctx context.Context, channel string, payload []byte) error
	// Subscribe returns a channel delivering raw message payloads for the given
	// channel until ctx is cancelled.
	Subscribe(ctx context.Context, channel string) (<-chan []byte, error)
	// Set stores a key (with optional TTL in seconds; 0 = no expiry).
	Set(ctx context.Context, key string, value []byte, ttlSeconds int) error
	// Close releases bus resources.
	Close() error
}

// RedisBus is the production Bus backed by go-redis.
type RedisBus struct {
	client *redis.Client
}

// NewRedisBus dials redisURL and returns a RedisBus.
func NewRedisBus(redisURL string) (*RedisBus, error) {
	opt, err := redis.ParseURL(redisURL)
	if err != nil {
		return nil, err
	}
	return &RedisBus{client: redis.NewClient(opt)}, nil
}

// Publish implements Bus.
func (b *RedisBus) Publish(ctx context.Context, channel string, payload []byte) error {
	return b.client.Publish(ctx, channel, payload).Err()
}

// Subscribe implements Bus. The returned channel is closed when ctx is done.
func (b *RedisBus) Subscribe(ctx context.Context, channel string) (<-chan []byte, error) {
	sub := b.client.Subscribe(ctx, channel)
	if _, err := sub.Receive(ctx); err != nil {
		_ = sub.Close()
		return nil, err
	}
	out := make(chan []byte, 256)
	go func() {
		defer close(out)
		defer sub.Close()
		ch := sub.Channel()
		for {
			select {
			case <-ctx.Done():
				return
			case msg, ok := <-ch:
				if !ok {
					return
				}
				select {
				case out <- []byte(msg.Payload):
				case <-ctx.Done():
					return
				}
			}
		}
	}()
	return out, nil
}

// Set implements Bus.
func (b *RedisBus) Set(ctx context.Context, key string, value []byte, ttlSeconds int) error {
	var ttl time.Duration
	if ttlSeconds > 0 {
		ttl = time.Duration(ttlSeconds) * time.Second
	}
	return b.client.Set(ctx, key, value, ttl).Err()
}

// Close implements Bus.
func (b *RedisBus) Close() error { return b.client.Close() }
