import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { api } from "./api";
import type {
  CommandResult,
  EntityDetail,
  EntityGenomeOut,
  EntityMineItem,
  GenomeListItem,
  GenomeOut,
  GenomeToolResult,
  LeaderboardEntry,
  LineageNode,
  LineageStats,
  SpawnPoolCreate,
  SpawnPoolOut,
  SpawnPoolUpdate,
  StatsMsg,
  TraitsConfig,
  WorldStatus,
} from "./types";

// ---- genomes ----
export function useGenomes() {
  return useQuery({ queryKey: ["genomes"], queryFn: () => api.get<GenomeListItem[]>("/genomes") });
}

export function useGenome(id: string | undefined) {
  return useQuery({
    queryKey: ["genome", id],
    queryFn: () => api.get<GenomeOut>(`/genomes/${id}`),
    enabled: !!id,
  });
}

export function useTraitsConfig() {
  return useQuery({
    queryKey: ["traits-config"],
    queryFn: () => api.get<TraitsConfig>("/genome/traits-config"),
    staleTime: Infinity,
  });
}

export function useCreateGenome() {
  const qc = useQueryClient();
  return useMutation({
    mutationFn: (body: { name: string; description?: string; raw_bytes: string }) =>
      api.post<GenomeOut>("/genomes", body),
    onSuccess: () => qc.invalidateQueries({ queryKey: ["genomes"] }),
  });
}

export function useDeleteGenome() {
  const qc = useQueryClient();
  return useMutation({
    mutationFn: (id: string) => api.del<void>(`/genomes/${id}`),
    onSuccess: () => qc.invalidateQueries({ queryKey: ["genomes"] }),
  });
}

export function randomGenome(numExonBlocks = 3) {
  return api.post<GenomeToolResult>("/genome/random", { num_exon_blocks: numExonBlocks }, false);
}

export function decodeGenome(rawBytes: string) {
  return api.post<{ traits: Record<string, unknown> }>("/genome/decode", { raw_bytes: rawBytes }, false);
}

export function crossoverGenomes(a: string, b: string) {
  return api.post<GenomeToolResult>("/genome/crossover", { genome_a: a, genome_b: b }, false);
}

// ---- entities ----
export function useMyEntities(aliveOnly: boolean, limit = 100) {
  return useQuery({
    queryKey: ["entities-mine", aliveOnly, limit],
    queryFn: () =>
      api.get<EntityMineItem[]>("/entities/mine", { alive_only: aliveOnly, limit }),
  });
}

export function useEntity(id: string | undefined) {
  return useQuery({
    queryKey: ["entity", id],
    queryFn: () => api.get<EntityDetail>(`/entities/${id}`),
    enabled: !!id,
  });
}

export function useEntityGenome(id: string | undefined) {
  return useQuery({
    queryKey: ["entity-genome", id],
    queryFn: () => api.get<EntityGenomeOut>(`/entities/${id}/genome`),
    enabled: !!id,
  });
}

// ---- spawn pools ----
export function useSpawnPools() {
  return useQuery({
    queryKey: ["spawn-pools"],
    queryFn: () => api.get<SpawnPoolOut[]>("/spawn-pools"),
  });
}

export function useCreateSpawnPool() {
  const qc = useQueryClient();
  return useMutation({
    mutationFn: (body: SpawnPoolCreate) => api.post<SpawnPoolOut>("/spawn-pools", body),
    onSuccess: () => qc.invalidateQueries({ queryKey: ["spawn-pools"] }),
  });
}

export function useUpdateSpawnPool() {
  const qc = useQueryClient();
  return useMutation({
    mutationFn: ({ id, body }: { id: string; body: SpawnPoolUpdate }) =>
      api.patch<SpawnPoolOut>(`/spawn-pools/${id}`, body),
    onSuccess: () => qc.invalidateQueries({ queryKey: ["spawn-pools"] }),
  });
}

export function useDeleteSpawnPool() {
  const qc = useQueryClient();
  return useMutation({
    mutationFn: (id: string) => api.del<void>(`/spawn-pools/${id}`),
    onSuccess: () => qc.invalidateQueries({ queryKey: ["spawn-pools"] }),
  });
}

export function useSeedSpawnPool() {
  const qc = useQueryClient();
  return useMutation({
    mutationFn: ({ id, count }: { id: string; count: number }) =>
      api.post<SpawnPoolOut>(`/spawn-pools/${id}/seed?count=${count}`),
    onSuccess: () => qc.invalidateQueries({ queryKey: ["spawn-pools"] }),
  });
}

// ---- world ----
export function useWorldStatus(pollMs = 5000) {
  return useQuery({
    queryKey: ["world-status"],
    queryFn: () => api.get<WorldStatus>("/world/status"),
    refetchInterval: pollMs,
  });
}

export function useWorldControl() {
  const qc = useQueryClient();
  const invalidate = () => qc.invalidateQueries({ queryKey: ["world-status"] });
  return {
    play: useMutation({ mutationFn: () => api.post<CommandResult>("/world/play"), onSuccess: invalidate }),
    pause: useMutation({ mutationFn: () => api.post<CommandResult>("/world/pause"), onSuccess: invalidate }),
    reset: useMutation({ mutationFn: () => api.post<CommandResult>("/world/reset"), onSuccess: invalidate }),
    speed: useMutation({
      mutationFn: (tickRate: number) => api.post<CommandResult>("/world/speed", { tick_rate: tickRate }),
      onSuccess: invalidate,
    }),
  };
}

export function useStatsHistory(limit = 200) {
  return useQuery({
    queryKey: ["stats-history", limit],
    queryFn: () => api.get<StatsMsg[]>("/world/stats/history", { limit }),
    refetchInterval: 10000,
  });
}

// ---- lineage ----
export function useLineageTree(id: string | undefined, maxDepth = 10) {
  return useQuery({
    queryKey: ["lineage-tree", id, maxDepth],
    queryFn: () => api.get<LineageNode>(`/lineage/${id}/tree`, { max_depth: maxDepth }),
    enabled: !!id,
  });
}

export function useLineageStats(id: string | undefined) {
  return useQuery({
    queryKey: ["lineage-stats", id],
    queryFn: () => api.get<LineageStats>(`/lineage/${id}/stats`),
    enabled: !!id,
  });
}

// ---- leaderboard ----
export type LeaderboardKind = "" | "/longest" | "/generations";

export function useLeaderboard(kind: LeaderboardKind) {
  return useQuery({
    queryKey: ["leaderboard", kind],
    queryFn: () => api.get<LeaderboardEntry[]>(`/leaderboard${kind}`),
    refetchInterval: 15000,
  });
}
