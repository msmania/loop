import { useState } from "react";
import { ApiError } from "@/lib/api";
import {
  useCreateSpawnPool,
  useDeleteSpawnPool,
  useGenomes,
  useSeedSpawnPool,
  useSpawnPools,
  useUpdateSpawnPool,
} from "@/lib/hooks";
import { WORLD } from "@/lib/types";
import type { SpawnPoolOut } from "@/lib/types";
import { Badge, Button, Card, ErrorText, Field, Input, PageTitle, Select, Spinner } from "@/components/ui";

export function SpawnPoolsPage() {
  const pools = useSpawnPools();
  const genomes = useGenomes();
  const create = useCreateSpawnPool();
  const seed = useSeedSpawnPool();
  const del = useDeleteSpawnPool();
  const update = useUpdateSpawnPool();

  const [genomeId, setGenomeId] = useState("");
  const [zone, setZone] = useState({ min_x: 0, min_y: 0, max_x: 20, max_y: 20 });
  const [rate, setRate] = useState(0.2);
  const [cap, setCap] = useState(50);
  const [error, setError] = useState<string | null>(null);

  async function submit(e: React.FormEvent) {
    e.preventDefault();
    setError(null);
    if (!genomeId) {
      setError("Select a genome first.");
      return;
    }
    try {
      await create.mutateAsync({
        genome_id: genomeId,
        zone,
        rate_per_tick: rate,
        cap,
        enabled: true,
      });
    } catch (err) {
      setError(err instanceof ApiError ? err.message : "Failed to create pool");
    }
  }

  return (
    <div className="h-full overflow-y-auto p-4">
      <PageTitle
        title="Spawn Pools"
        subtitle={`Continuously seed a genome into a zone of the ${WORLD.maxX}×${WORLD.maxY} world.`}
      />

      <div className="grid grid-cols-1 gap-4 lg:grid-cols-[1fr_1.4fr]">
        <Card>
          <h2 className="mb-3 text-sm font-semibold text-slate-200">New pool</h2>
          <form onSubmit={submit} className="flex flex-col gap-3">
            <Field label="Genome">
              <Select value={genomeId} onChange={(e) => setGenomeId(e.target.value)}>
                <option value="">Select a genome…</option>
                {genomes.data?.map((g) => (
                  <option key={g.id} value={g.id}>
                    {g.name}
                  </option>
                ))}
              </Select>
            </Field>
            {genomes.data && genomes.data.length === 0 && (
              <p className="text-xs text-amber-400">
                No genomes yet — create one in the Genome Lab first.
              </p>
            )}

            <div className="grid grid-cols-4 gap-2">
              <NumField label="min x" value={zone.min_x} onChange={(v) => setZone({ ...zone, min_x: v })} />
              <NumField label="min y" value={zone.min_y} onChange={(v) => setZone({ ...zone, min_y: v })} />
              <NumField label="max x" value={zone.max_x} onChange={(v) => setZone({ ...zone, max_x: v })} />
              <NumField label="max y" value={zone.max_y} onChange={(v) => setZone({ ...zone, max_y: v })} />
            </div>

            <div className="grid grid-cols-2 gap-2">
              <NumField label="rate / tick" value={rate} step={0.1} onChange={setRate} />
              <NumField label="cap" value={cap} onChange={setCap} />
            </div>

            <ErrorText>{error}</ErrorText>
            <Button type="submit" disabled={create.isPending}>
              {create.isPending ? "Creating…" : "Create pool"}
            </Button>
          </form>
        </Card>

        <Card>
          <h2 className="mb-3 text-sm font-semibold text-slate-200">Your pools</h2>
          {pools.isLoading ? (
            <Spinner />
          ) : pools.data && pools.data.length > 0 ? (
            <ul className="flex flex-col gap-2">
              {pools.data.map((p) => (
                <PoolRow
                  key={p.id}
                  pool={p}
                  onToggle={() => update.mutate({ id: p.id, body: { enabled: !p.enabled } })}
                  onSeed={() => seed.mutate({ id: p.id, count: 10 })}
                  onDelete={() => del.mutate(p.id)}
                  busy={update.isPending || seed.isPending || del.isPending}
                />
              ))}
            </ul>
          ) : (
            <p className="text-sm text-slate-500">No spawn pools yet.</p>
          )}
        </Card>
      </div>
    </div>
  );
}

function NumField({
  label,
  value,
  onChange,
  step,
}: {
  label: string;
  value: number;
  onChange: (v: number) => void;
  step?: number;
}) {
  return (
    <Field label={label}>
      <Input
        type="number"
        step={step ?? 1}
        value={value}
        onChange={(e) => onChange(Number(e.target.value))}
      />
    </Field>
  );
}

function PoolRow({
  pool,
  onToggle,
  onSeed,
  onDelete,
  busy,
}: {
  pool: SpawnPoolOut;
  onToggle: () => void;
  onSeed: () => void;
  onDelete: () => void;
  busy: boolean;
}) {
  return (
    <li className="flex items-center justify-between rounded-md bg-slate-800/40 px-3 py-2">
      <div className="text-sm">
        <div className="flex items-center gap-2">
          <Badge color={pool.enabled ? "#4ade80" : "#64748b"}>
            {pool.enabled ? "active" : "paused"}
          </Badge>
          <span className="text-slate-300">
            zone ({pool.zone_min_x},{pool.zone_min_y})–({pool.zone_max_x},{pool.zone_max_y})
          </span>
        </div>
        <div className="mt-0.5 text-xs text-slate-500">
          rate {pool.rate_per_tick}/tick · cap {pool.cap}
        </div>
      </div>
      <div className="flex gap-1">
        <Button variant="subtle" onClick={onSeed} disabled={busy} title="Seed 10 now">
          + Seed
        </Button>
        <Button variant="ghost" onClick={onToggle} disabled={busy}>
          {pool.enabled ? "Pause" : "Resume"}
        </Button>
        <Button variant="ghost" onClick={onDelete} disabled={busy} title="Delete">
          🗑
        </Button>
      </div>
    </li>
  );
}
