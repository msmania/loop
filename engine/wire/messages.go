package wire

import "fmt"

// ---- Channel & key naming -------------------------------------------------- //
//
// All pub/sub channels and keys are namespaced by world id so a future
// multi-world deployment needs no protocol change. For the single shared world
// the id is "main".

// Channels namespaces the Redis channel/key names for one world.
type Channels struct {
	Snapshot    string // engine -> API: throttled position frames
	Stats       string // engine -> API: per-tick telemetry
	Events      string // engine -> API: per-tick interaction events
	Status      string // engine -> API: world status / command acks
	Commands    string // API -> engine: control + spawn-pool commands
	CurrentTick string // key: latest completed tick (string int)
	StatusState string // key: latest status JSON (for /health + reconnect)
	SnapshotKey string // key: latest full snapshot JSON (TTL, for WS join)
}

// ChannelsFor builds the channel/key set for a world id.
func ChannelsFor(worldID string) Channels {
	p := fmt.Sprintf("engine:world:%s", worldID)
	return Channels{
		Snapshot:    p + ":snapshot",
		Stats:       p + ":stats",
		Events:      p + ":events",
		Status:      p + ":status",
		Commands:    p + ":commands",
		CurrentTick: p + ":current_tick",
		StatusState: p + ":status:state",
		SnapshotKey: p + ":snapshot:latest",
	}
}

// ---- Engine -> API messages ------------------------------------------------ //

// EntitySnap is one entity's renderable state. Keys are short to keep frames
// small at high entity counts.
type EntitySnap struct {
	ID    string  `json:"id"`              // entity UUID
	X     float64 `json:"x"`               // world x
	Y     float64 `json:"y"`               // world y
	E     float64 `json:"e"`               // energy fraction 0..1
	G     int     `json:"g"`               // generation
	Diet  string  `json:"diet"`            // diet enum
	Sex   int     `json:"sex"`             // 0=female 1=male
	Inf   int     `json:"inf"`             // SEIRD state 0..4 (S,E,I,R,D)
	Sz    float64 `json:"sz"`              // size (render radius)
	Owner string  `json:"owner,omitempty"` // owning user UUID
}

// SnapshotMsg is a position frame. Full frames carry every entity; delta frames
// carry only moved/changed entities plus the Removed list.
type SnapshotMsg struct {
	Type     string       `json:"type"` // "snapshot"
	World    string       `json:"world"`
	Tick     int          `json:"tick"`
	Full     bool         `json:"full"`
	Sampled  bool         `json:"sampled,omitempty"` // true when entities is a sample of a larger population
	Count    int          `json:"count"`             // true living population (even if sampled)
	Entities []EntitySnap `json:"entities"`
	Removed  []string     `json:"removed,omitempty"`
}

// StatsMsg is per-tick population telemetry.
type StatsMsg struct {
	Type       string         `json:"type"` // "stats"
	World      string         `json:"world"`
	Tick       int            `json:"tick"`
	Alive      int            `json:"alive"`
	Births     int            `json:"births"`
	Deaths     int            `json:"deaths"`
	Infected   int            `json:"infected"`
	Recovered  int            `json:"recovered"`
	MeanEnergy float64        `json:"mean_energy"`
	MaxGen     int            `json:"max_gen"`
	DietCounts map[string]int `json:"diet_counts"`
	Pools      map[string]int `json:"pools"` // poolID -> live count
}

// Event is a single interaction/lifecycle event for visualization and lineage
// projection. Only the fields relevant to K are populated.
type Event struct {
	K       string  `json:"k"`           // combat|mate|predation|infect|death|birth|env
	A       string  `json:"a,omitempty"` // primary actor UUID
	B       string  `json:"b,omitempty"` // secondary actor UUID
	X       float64 `json:"x,omitempty"`
	Y       float64 `json:"y,omitempty"`
	Win     string  `json:"win,omitempty"`     // combat winner UUID
	Pred    string  `json:"pred,omitempty"`    // predation predator UUID
	Prey    string  `json:"prey,omitempty"`    // predation prey UUID
	Src     string  `json:"src,omitempty"`     // infection source UUID
	Dst     string  `json:"dst,omitempty"`     // infection target UUID
	Path    string  `json:"path,omitempty"`    // pathogen name
	ID      string  `json:"id,omitempty"`      // birth/death entity UUID
	ParentA string  `json:"parentA,omitempty"` // birth parent A UUID
	ParentB string  `json:"parentB,omitempty"` // birth parent B UUID
	Gen     int     `json:"gen,omitempty"`     // birth generation
	Owner   string  `json:"owner,omitempty"`   // birth owner UUID
	Diet    string  `json:"diet,omitempty"`    // birth: child's expressed diet (for leaderboard)
	Cause   string  `json:"cause,omitempty"`   // death cause
	Name    string  `json:"name,omitempty"`    // env event name
}

// EventsMsg batches the events produced in a single tick.
type EventsMsg struct {
	Type   string  `json:"type"` // "events"
	World  string  `json:"world"`
	Tick   int     `json:"tick"`
	Events []Event `json:"events"`
}

// StatusMsg reports world control state and acknowledges commands.
type StatusMsg struct {
	Type        string  `json:"type"` // "status"
	World       string  `json:"world"`
	Running     bool    `json:"running"`
	TickRate    float64 `json:"tick_rate"`
	Tick        int     `json:"tick"`
	EntityCount int     `json:"entity_count"`
	Ack         string  `json:"ack,omitempty"` // correlates to Command.ID
	OK          bool    `json:"ok"`
	Error       string  `json:"error,omitempty"`
}

// ---- API -> engine commands ------------------------------------------------ //

// Command verbs.
const (
	CmdPlay       = "play"
	CmdPause      = "pause"
	CmdSetSpeed   = "set_speed"
	CmdReset      = "reset"
	CmdAddPool    = "add_spawn_pool"
	CmdUpdatePool = "update_spawn_pool"
	CmdRemovePool = "remove_spawn_pool"
	CmdSeedNow    = "seed_now"
)

// Zone is an axis-aligned rectangular spawn region in world coordinates.
type Zone struct {
	MinX float64 `json:"min_x"`
	MinY float64 `json:"min_y"`
	MaxX float64 `json:"max_x"`
	MaxY float64 `json:"max_y"`
}

// PoolSpec describes a spawn pool carried on add/update commands.
type PoolSpec struct {
	ID          string  `json:"id"`
	OwnerID     string  `json:"owner_id"`
	Zone        Zone    `json:"zone"`
	RatePerTick float64 `json:"rate_per_tick"`
	Cap         int     `json:"cap"`
	Enabled     bool    `json:"enabled"`
	Genome      string  `json:"genome"` // base64 diploid (160B) or haploid (80B) template
}

// Command is the API->engine control message published on the commands channel.
type Command struct {
	Type     string    `json:"type"` // "command"
	Cmd      string    `json:"cmd"`
	ID       string    `json:"id,omitempty"` // correlation id for the status ack
	TickRate float64   `json:"tick_rate,omitempty"`
	Pool     *PoolSpec `json:"pool,omitempty"`
	PoolID   string    `json:"pool_id,omitempty"`
	Count    int       `json:"count,omitempty"`
}
