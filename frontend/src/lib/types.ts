// Types mirror the ALife FastAPI contract exactly.

export interface UserOut {
  id: string;
  username: string;
  email: string;
  is_admin: boolean;
  created_at: string;
}

export interface TokenResponse {
  access_token: string;
  token_type: string;
  user: UserOut;
}

// ---- entities ----
export interface EntityOut {
  id: string;
  owner_id: string | null;
  genome_id: string | null;
  parent_a_id: string | null;
  parent_b_id: string | null;
  name: string | null;
  born_tick: number;
  death_tick: number | null;
  cause_of_death: string | null;
  alive: boolean;
  generation: number;
  traits_snapshot: Record<string, unknown>;
  created_at: string;
}

export interface EntityDetail extends EntityOut {
  traits: Record<string, unknown>;
}

export interface EntityMineItem extends EntityOut {
  total_descendants: number;
  alive_descendants: number;
  generations_deep: number;
}

export interface EntityGenomeOut {
  raw_bytes: string;
  traits: Record<string, unknown>;
}

// ---- genomes ----
export interface GenomeOut {
  id: string;
  owner_id: string | null;
  name: string;
  description: string | null;
  raw_bytes: string;
  genome_size: number;
  gene_count: number;
  traits: Record<string, unknown>;
  created_at: string;
}

export interface GenomeListItem {
  id: string;
  name: string;
  genome_size: number;
  gene_count: number;
  created_at: string;
}

export interface GenomeToolResult {
  raw_bytes: string;
  traits: Record<string, unknown>;
}

export interface TraitDescriptor {
  name: string;
  gene_id: number;
  bit_width: number;
  map_func: string;
  min?: number;
  max?: number;
  values?: string[];
  dominance?: string;
  tags?: string[];
  severity?: string;
  dominance_type?: string;
}

export interface TraitsConfig {
  traits: TraitDescriptor[];
}

// ---- spawn pools ----
export interface Zone {
  min_x: number;
  min_y: number;
  max_x: number;
  max_y: number;
}

export interface SpawnPoolCreate {
  genome_id: string;
  zone: Zone;
  rate_per_tick: number;
  cap: number;
  enabled: boolean;
}

export interface SpawnPoolUpdate {
  zone?: Zone | null;
  rate_per_tick?: number | null;
  cap?: number | null;
  enabled?: boolean | null;
}

export interface SpawnPoolOut {
  id: string;
  owner_id: string;
  genome_id: string;
  world_id: string;
  zone_min_x: number;
  zone_min_y: number;
  zone_max_x: number;
  zone_max_y: number;
  rate_per_tick: number;
  cap: number;
  enabled: boolean;
  created_at: string;
}

// ---- world ----
export interface WorldStatus {
  world: string;
  running: boolean;
  tick_rate: number;
  tick: number;
  entity_count: number;
  engine_connected: boolean;
}

export interface CommandResult {
  ok: boolean;
  acknowledged: boolean;
  status: WorldStatus | null;
  error: string | null;
}

// ---- lineage / leaderboard ----
export interface LineageStats {
  total_descendants: number;
  alive_descendants: number;
  generations_deep: number;
  avg_lifespan_ticks: number;
  dominant_diet: string | null;
}

export interface LineageNode {
  entity: EntityOut;
  children: LineageNode[];
}

export interface LeaderboardEntry {
  owner_id: string;
  username: string;
  total_descendants: number;
  longest_lived_ticks: number;
  generations_deep: number;
  dominant_diet: string | null;
  snapshot_tick: number;
}

// ---- websocket frames ----
export interface EntitySnap {
  id: string;
  x: number;
  y: number;
  e: number; // energy fraction 0..1
  g: number; // generation
  diet: string;
  sex: number; // 0 female, 1 male
  inf: number; // SEIRD 0..4
  sz: number; // size
  owner?: string;
}

export interface HelloMsg {
  type: "hello";
  world: string;
  tick: number;
  tick_rate: number;
  running: boolean;
  user_id: string | null;
  is_admin: boolean;
}

export interface SnapshotMsg {
  type: "snapshot";
  world: string;
  tick: number;
  full: boolean;
  sampled?: boolean;
  count: number;
  entities: EntitySnap[];
  removed?: string[];
}

export interface StatsMsg {
  type: "stats";
  world: string;
  tick: number;
  alive: number;
  births: number;
  deaths: number;
  infected: number;
  recovered: number;
  mean_energy: number;
  max_gen: number;
  diet_counts: Record<string, number>;
  pools: Record<string, number>;
}

export interface WsEvent {
  k: string;
  a?: string;
  b?: string;
  x?: number;
  y?: number;
  win?: string;
  pred?: string;
  prey?: string;
  id?: string;
  name?: string;
  cause?: string;
}

export interface EventsMsg {
  type: "events";
  world: string;
  tick: number;
  events: WsEvent[];
}

export interface StatusMsg {
  type: "status";
  world: string;
  running: boolean;
  tick_rate: number;
  tick: number;
  entity_count: number;
  ack?: string;
  ok: boolean;
  error?: string;
}

export type ServerMessage =
  | HelloMsg
  | SnapshotMsg
  | StatsMsg
  | EventsMsg
  | StatusMsg
  | { type: "ack"; viewport?: [number, number, number, number]; following?: string | null }
  | { type: "pong" }
  | { type: "error"; code: string; message: string };

// world bounds (config: world_width/height = 80, origin 0,0)
export const WORLD = { minX: 0, minY: 0, maxX: 80, maxY: 80 } as const;

export const DIET_COLORS: Record<string, string> = {
  herbivore: "#4ade80",
  carnivore: "#f87171",
  omnivore: "#fbbf24",
};

export const SEIRD = ["S", "E", "I", "R", "D"];
