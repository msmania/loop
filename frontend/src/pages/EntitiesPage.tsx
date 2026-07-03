import { useState } from "react";
import { Link } from "react-router-dom";
import { useMyEntities } from "@/lib/hooks";
import { DIET_COLORS } from "@/lib/types";
import { Badge, Card, PageTitle, Spinner } from "@/components/ui";

export function EntitiesPage() {
  const [aliveOnly, setAliveOnly] = useState(false);
  const { data, isLoading } = useMyEntities(aliveOnly);

  return (
    <div className="h-full overflow-y-auto p-4">
      <div className="flex items-center justify-between">
        <PageTitle title="My Entities" subtitle="Everything descended from your placements." />
        <label className="flex items-center gap-2 text-sm text-slate-400">
          <input
            type="checkbox"
            checked={aliveOnly}
            onChange={(e) => setAliveOnly(e.target.checked)}
            className="accent-emerald-500"
          />
          Alive only
        </label>
      </div>

      <Card>
        {isLoading ? (
          <Spinner />
        ) : data && data.length > 0 ? (
          <div className="overflow-x-auto">
            <table className="w-full text-sm">
              <thead>
                <tr className="border-b border-slate-800 text-left text-xs uppercase text-slate-500">
                  <th className="py-2 pr-4">Name</th>
                  <th className="py-2 pr-4">Status</th>
                  <th className="py-2 pr-4">Diet</th>
                  <th className="py-2 pr-4">Gen</th>
                  <th className="py-2 pr-4">Descendants</th>
                  <th className="py-2 pr-4">Depth</th>
                  <th className="py-2 pr-4"></th>
                </tr>
              </thead>
              <tbody>
                {data.map((e) => {
                  const diet = e.traits_snapshot?.diet as string | undefined;
                  return (
                    <tr key={e.id} className="border-b border-slate-900 hover:bg-slate-800/30">
                      <td className="py-2 pr-4 text-slate-200">{e.name ?? "unnamed"}</td>
                      <td className="py-2 pr-4">
                        <Badge color={e.alive ? "#4ade80" : "#64748b"}>
                          {e.alive ? "alive" : (e.cause_of_death ?? "dead")}
                        </Badge>
                      </td>
                      <td className="py-2 pr-4">
                        {diet ? <Badge color={DIET_COLORS[diet]}>{diet}</Badge> : "—"}
                      </td>
                      <td className="py-2 pr-4 text-slate-300">{e.generation}</td>
                      <td className="py-2 pr-4 text-slate-300">
                        {e.total_descendants}
                        <span className="text-slate-500"> ({e.alive_descendants} alive)</span>
                      </td>
                      <td className="py-2 pr-4 text-slate-300">{e.generations_deep}</td>
                      <td className="py-2 pr-4">
                        <Link to={`/entities/${e.id}`} className="text-emerald-400 hover:underline">
                          lineage →
                        </Link>
                      </td>
                    </tr>
                  );
                })}
              </tbody>
            </table>
          </div>
        ) : (
          <p className="text-sm text-slate-500">
            No entities yet. Create a genome and a spawn pool to populate the world.
          </p>
        )}
      </Card>
    </div>
  );
}
