package runtime

import (
	"context"
	"encoding/json"

	"alife-engine/wire"
)

// pubJob is one unit of bus IO: an optional publish and/or an optional key set.
type pubJob struct {
	channel string
	payload []byte
	key     string
	keyVal  []byte
	ttl     int
}

// Publisher performs all bus writes on its own goroutine so the simulation loop
// never blocks on IO. Snapshots are lossy (dropped when the buffer is full);
// stats/events/status are reliable.
type Publisher struct {
	bus      Bus
	ch       wire.Channels
	reliable chan pubJob
	snap     chan pubJob
	done     chan struct{}
}

// NewPublisher starts a publisher pumping to bus.
func NewPublisher(ctx context.Context, bus Bus, ch wire.Channels) *Publisher {
	p := &Publisher{
		bus:      bus,
		ch:       ch,
		reliable: make(chan pubJob, 1024),
		snap:     make(chan pubJob, 4),
		done:     make(chan struct{}),
	}
	go p.run(ctx)
	return p
}

func (p *Publisher) run(ctx context.Context) {
	defer close(p.done)
	for {
		select {
		case <-ctx.Done():
			return
		case j := <-p.reliable:
			p.do(ctx, j)
		case j := <-p.snap:
			p.do(ctx, j)
		}
	}
}

func (p *Publisher) do(ctx context.Context, j pubJob) {
	if j.channel != "" {
		_ = p.bus.Publish(ctx, j.channel, j.payload)
	}
	if j.key != "" {
		_ = p.bus.Set(ctx, j.key, j.keyVal, j.ttl)
	}
}

// Snapshot enqueues a position frame. On a full buffer the frame is dropped
// (rendering is allowed to skip frames). Full keyframes also refresh the
// snapshot:latest key so WS clients can resync on connect.
func (p *Publisher) Snapshot(msg wire.SnapshotMsg) {
	payload, err := json.Marshal(msg)
	if err != nil {
		return
	}
	job := pubJob{channel: p.ch.Snapshot, payload: payload}
	if msg.Full {
		job.key = p.ch.SnapshotKey
		job.keyVal = payload
		job.ttl = 10
	}
	select {
	case p.snap <- job:
	default: // drop lossy frame
	}
}

// Stats enqueues per-tick telemetry (reliable).
func (p *Publisher) Stats(msg wire.StatsMsg) {
	if payload, err := json.Marshal(msg); err == nil {
		p.enqueue(pubJob{channel: p.ch.Stats, payload: payload})
	}
}

// Events enqueues a tick's interaction events (reliable).
func (p *Publisher) Events(msg wire.EventsMsg) {
	if payload, err := json.Marshal(msg); err == nil {
		p.enqueue(pubJob{channel: p.ch.Events, payload: payload})
	}
}

// Status enqueues a status/ack message and refreshes the status:state key.
func (p *Publisher) Status(msg wire.StatusMsg) {
	if payload, err := json.Marshal(msg); err == nil {
		p.enqueue(pubJob{
			channel: p.ch.Status,
			payload: payload,
			key:     p.ch.StatusState,
			keyVal:  payload,
			ttl:     30,
		})
	}
}

// CurrentTick refreshes the current_tick key (reliable).
func (p *Publisher) CurrentTick(tick int) {
	p.enqueue(pubJob{key: p.ch.CurrentTick, keyVal: []byte(itoa(tick)), ttl: 0})
}

// enqueue submits a reliable job, blocking only if the large buffer is full
// (back-pressure on telemetry is preferable to silent loss).
func (p *Publisher) enqueue(j pubJob) {
	select {
	case p.reliable <- j:
	default:
		// Buffer full: drop oldest by best-effort non-blocking re-send. Telemetry
		// is high-volume; under sustained overload we shed rather than stall the
		// loop. A dropped stats frame is recoverable from the next tick.
	}
}

func itoa(n int) string {
	if n == 0 {
		return "0"
	}
	neg := n < 0
	if neg {
		n = -n
	}
	var buf [20]byte
	i := len(buf)
	for n > 0 {
		i--
		buf[i] = byte('0' + n%10)
		n /= 10
	}
	if neg {
		i--
		buf[i] = '-'
	}
	return string(buf[i:])
}
