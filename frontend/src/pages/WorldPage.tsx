import { useEffect, useState } from "react";
import { Link } from "react-router-dom";
import { useAuth } from "@/auth/AuthContext";
import { api } from "@/lib/api";
import type { EntityDetail, WsEvent } from "@/lib/types";
import { DIET_COLORS } from "@/lib/types";
import { Badge, Card } from "@/components/ui";
import { WorldCanvas } from "@/components/world/WorldCanvas";
import { AdminControls } from "@/components/world/AdminControls";
import { useWorldSocket } from "@/components/world/useWorldSocket";
import type { StatsMsg } from "@/lib/types";

export function WorldPage() {
  const { user } = useAuth();
  const { entitiesRef, stats, status, events, wsState } = useWorldSocket();
  const [selectedId, setSelectedId] = useState<string | null>(null);

  return (
    <div className="flex h-full">
      <div className="relative flex-1 bg-[#0b1220]">
        <WorldCanvas entitiesRef={entitiesRef} selectedId={selectedId} onSelect={setSelectedId} />
        <div className="pointer-events-none absolute left-3 top-3 flex items-center gap-2 text-xs">
          <ConnDot state={wsState} />
          <span className="rounded bg-slate-900/80 px-2 py-1 text-slate-300">
            tick {status.tick.toLocaleString()} · {status.count.toLocaleString()} alive ·{" "}
            {status.running ? `${Math.round(status.tickRate)}×` : "paused"}
          </span>
        </div>
      </div>

      <aside className="flex w-80 flex-col gap-3 overflow-y-auto border-l border-slate-800 p-3">
        {user?.is_admin && (
          <Card>
            <h2 className="mb-2 text-sm font-semibold text-slate-200">World control</h2>
            <AdminControls status={status} />
          </Card>
        )}

        <StatsPanel stats={stats} />

        {selectedId && <SelectedEntity id={selectedId} onClose={() => setSelectedId(null)} />}

        <EventTicker events={events} />
      </aside>
    </div>
  );
}

function ConnDot({ state }: { state: string }) {
  const color = state === "open" ? "#4ade80" : state === "connecting" ? "#fbbf24" : "#f87171";
  return (
    <span className="flex items-center gap-1 rounded bg-slate-900/80 px-2 py-1 text-slate-300">
      <span className="h-2 w-2 rounded-full" style={{ backgroundColor: color }} />
      {state}
    </span>
  );
}

function StatsPanel({ stats }: { stats: StatsMsg | null }) {
  return (
    <Card>
      <h2 className="mb-2 text-sm font-semibold text-slate-200">Population</h2>
      {!stats ? (
        <p className="text-sm text-slate-500">Waiting for engine…</p>
      ) : (
        <div className="flex flex-col gap-2">
          <div className="grid grid-cols-2 gap-2 text-sm">
            <Stat label="Alive" value={stats.alive} />
            <Stat label="Max gen" value={stats.max_gen} />
            <Stat label="Births" value={stats.births} accent="#4ade80" />
            <Stat label="Deaths" value={stats.deaths} accent="#f87171" />
            <Stat label="Infected" value={stats.infected} accent="#e879f9" />
            <Stat label="Mean energy" value={stats.mean_energy.toFixed(1)} />
          </div>
          <div className="mt-1 flex flex-wrap gap-1">
            {Object.entries(stats.diet_counts ?? {}).map(([diet, n]) => (
              <Badge key={diet} color={DIET_COLORS[diet]}>
                {diet} {n}
              </Badge>
            ))}
          </div>
        </div>
      )}
    </Card>
  );
}

function Stat({ label, value, accent }: { label: string; value: number | string; accent?: string }) {
  return (
    <div className="rounded bg-slate-800/50 px-2 py-1.5">
      <div className="text-xs text-slate-400">{label}</div>
      <div className="text-lg font-semibold" style={{ color: accent ?? "#e6edf3" }}>
        {value}
      </div>
    </div>
  );
}

const EVENT_LABEL: Record<string, string> = {
  birth: "🐣 birth",
  death: "💀 death",
  combat: "⚔️ combat",
  mate: "❤️ mate",
  predation: "🦁 predation",
  infect: "🦠 infection",
  env: "🌩 event",
};

function EventTicker({ events }: { events: WsEvent[] }) {
  return (
    <Card className="flex-1">
      <h2 className="mb-2 text-sm font-semibold text-slate-200">Live events</h2>
      {events.length === 0 ? (
        <p className="text-sm text-slate-500">No events yet.</p>
      ) : (
        <ul className="flex flex-col gap-1 text-xs">
          {events.slice(0, 30).map((e, i) => (
            <li key={i} className="flex items-center gap-2 text-slate-400">
              <span className="text-slate-200">{EVENT_LABEL[e.k] ?? e.k}</span>
              {e.name && <span>{e.name}</span>}
              {e.cause && <span className="text-slate-500">({e.cause})</span>}
            </li>
          ))}
        </ul>
      )}
    </Card>
  );
}

function SelectedEntity({ id, onClose }: { id: string; onClose: () => void }) {
  const [entity, setEntity] = useState<EntityDetail | null>(null);
  const [notFound, setNotFound] = useState(false);

  useEffect(() => {
    let active = true;
    setEntity(null);
    setNotFound(false);
    api
      .get<EntityDetail>(`/entities/${id}`)
      .then((e) => active && setEntity(e))
      .catch(() => active && setNotFound(true));
    return () => {
      active = false;
    };
  }, [id]);

  return (
    <Card>
      <div className="mb-2 flex items-center justify-between">
        <h2 className="text-sm font-semibold text-slate-200">Selected</h2>
        <button onClick={onClose} className="text-xs text-slate-500 hover:text-slate-300">
          ✕
        </button>
      </div>
      {notFound ? (
        <p className="text-sm text-slate-500">
          Not yet persisted (id {id.slice(0, 8)}…). Newly spawned entities appear after their birth tick.
        </p>
      ) : !entity ? (
        <p className="text-sm text-slate-500">Loading…</p>
      ) : (
        <div className="flex flex-col gap-2 text-sm">
          <div className="flex items-center justify-between">
            <span className="text-slate-300">{entity.name ?? "unnamed"}</span>
            <Badge color={entity.alive ? "#4ade80" : "#64748b"}>
              {entity.alive ? "alive" : "dead"}
            </Badge>
          </div>
          <div className="grid grid-cols-2 gap-x-3 gap-y-1 text-xs text-slate-400">
            <span>Generation</span>
            <span className="text-slate-200">{entity.generation}</span>
            <span>Born tick</span>
            <span className="text-slate-200">{entity.born_tick}</span>
            {entity.traits.diet != null && (
              <>
                <span>Diet</span>
                <span className="text-slate-200">{String(entity.traits.diet)}</span>
              </>
            )}
          </div>
          <Link
            to={`/entities/${entity.id}`}
            className="mt-1 text-xs text-emerald-400 hover:underline"
          >
            View lineage →
          </Link>
        </div>
      )}
    </Card>
  );
}
