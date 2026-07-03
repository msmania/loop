import { Link, useParams } from "react-router-dom";
import { useEntity, useLineageStats, useLineageTree } from "@/lib/hooks";
import type { LineageNode } from "@/lib/types";
import { DIET_COLORS } from "@/lib/types";
import { Badge, Card, PageTitle, Spinner } from "@/components/ui";
import { TraitList } from "@/components/TraitList";

export function EntityDetailPage() {
  const { id } = useParams<{ id: string }>();
  const entity = useEntity(id);
  const stats = useLineageStats(id);
  const tree = useLineageTree(id, 6);

  if (entity.isLoading) return <div className="p-4"><Spinner /></div>;
  if (entity.isError || !entity.data) {
    return (
      <div className="p-4">
        <p className="text-sm text-slate-400">Entity not found.</p>
        <Link to="/entities" className="text-emerald-400 hover:underline">
          ← Back to my entities
        </Link>
      </div>
    );
  }

  const e = entity.data;

  return (
    <div className="h-full overflow-y-auto p-4">
      <Link to="/entities" className="text-sm text-slate-400 hover:text-slate-200">
        ← My entities
      </Link>
      <PageTitle
        title={e.name ?? "Unnamed entity"}
        subtitle={`Generation ${e.generation} · born tick ${e.born_tick}`}
      />

      <div className="grid grid-cols-1 gap-4 lg:grid-cols-3">
        <Card>
          <h2 className="mb-3 text-sm font-semibold text-slate-200">Overview</h2>
          <dl className="grid grid-cols-2 gap-y-1.5 text-sm">
            <dt className="text-slate-400">Status</dt>
            <dd>
              <Badge color={e.alive ? "#4ade80" : "#64748b"}>
                {e.alive ? "alive" : (e.cause_of_death ?? "dead")}
              </Badge>
            </dd>
            <dt className="text-slate-400">Died tick</dt>
            <dd className="text-slate-200">{e.death_tick ?? "—"}</dd>
            <dt className="text-slate-400">Parents</dt>
            <dd className="text-slate-200">
              <ParentLink id={e.parent_a_id} /> · <ParentLink id={e.parent_b_id} />
            </dd>
          </dl>
        </Card>

        <Card>
          <h2 className="mb-3 text-sm font-semibold text-slate-200">Lineage stats</h2>
          {stats.data ? (
            <dl className="grid grid-cols-2 gap-y-1.5 text-sm">
              <dt className="text-slate-400">Descendants</dt>
              <dd className="text-slate-200">{stats.data.total_descendants}</dd>
              <dt className="text-slate-400">Alive</dt>
              <dd className="text-slate-200">{stats.data.alive_descendants}</dd>
              <dt className="text-slate-400">Depth</dt>
              <dd className="text-slate-200">{stats.data.generations_deep}</dd>
              <dt className="text-slate-400">Avg lifespan</dt>
              <dd className="text-slate-200">{stats.data.avg_lifespan_ticks.toFixed(0)} ticks</dd>
              <dt className="text-slate-400">Dominant diet</dt>
              <dd>
                {stats.data.dominant_diet ? (
                  <Badge color={DIET_COLORS[stats.data.dominant_diet]}>
                    {stats.data.dominant_diet}
                  </Badge>
                ) : (
                  "—"
                )}
              </dd>
            </dl>
          ) : (
            <Spinner />
          )}
        </Card>

        <Card>
          <h2 className="mb-3 text-sm font-semibold text-slate-200">Traits</h2>
          <TraitList traits={e.traits} compact />
        </Card>
      </div>

      <Card className="mt-4">
        <h2 className="mb-3 text-sm font-semibold text-slate-200">Descendant tree</h2>
        {tree.data ? (
          <div className="overflow-x-auto">
            <TreeNode node={tree.data} depth={0} />
          </div>
        ) : (
          <Spinner />
        )}
      </Card>
    </div>
  );
}

function ParentLink({ id }: { id: string | null }) {
  if (!id) return <span className="text-slate-500">—</span>;
  return (
    <Link to={`/entities/${id}`} className="text-emerald-400 hover:underline">
      {id.slice(0, 8)}
    </Link>
  );
}

function TreeNode({ node, depth }: { node: LineageNode; depth: number }) {
  const e = node.entity;
  const diet = e.traits_snapshot?.diet as string | undefined;
  return (
    <div style={{ marginLeft: depth === 0 ? 0 : 16 }}>
      <div className="flex items-center gap-2 py-0.5 text-sm">
        <span className="text-slate-500">{depth > 0 ? "└" : "●"}</span>
        <Link to={`/entities/${e.id}`} className="text-slate-200 hover:text-emerald-400">
          {e.name ?? e.id.slice(0, 8)}
        </Link>
        {diet && <Badge color={DIET_COLORS[diet]}>{diet}</Badge>}
        <span className="text-xs text-slate-500">gen {e.generation}</span>
        {!e.alive && <span className="text-xs text-slate-600">✝</span>}
      </div>
      {node.children.map((c) => (
        <TreeNode key={c.entity.id} node={c} depth={depth + 1} />
      ))}
    </div>
  );
}
