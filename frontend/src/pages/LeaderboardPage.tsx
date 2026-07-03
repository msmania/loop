import { useState } from "react";
import { useLeaderboard } from "@/lib/hooks";
import type { LeaderboardKind } from "@/lib/hooks";
import { DIET_COLORS } from "@/lib/types";
import { Badge, Card, PageTitle, Spinner } from "@/components/ui";

const TABS: { key: LeaderboardKind; label: string; metric: string }[] = [
  { key: "", label: "Most descendants", metric: "total_descendants" },
  { key: "/longest", label: "Longest lived", metric: "longest_lived_ticks" },
  { key: "/generations", label: "Deepest lineage", metric: "generations_deep" },
];

export function LeaderboardPage() {
  const [tab, setTab] = useState<LeaderboardKind>("");
  const { data, isLoading } = useLeaderboard(tab);
  const active = TABS.find((t) => t.key === tab)!;

  return (
    <div className="h-full overflow-y-auto p-4">
      <PageTitle title="Leaderboard" subtitle="Who is winning the shared world." />

      <div className="mb-4 flex gap-1">
        {TABS.map((t) => (
          <button
            key={t.key}
            onClick={() => setTab(t.key)}
            className={
              "rounded-md px-3 py-1.5 text-sm transition-colors " +
              (tab === t.key
                ? "bg-slate-800 text-emerald-400"
                : "text-slate-300 hover:bg-slate-800/60")
            }
          >
            {t.label}
          </button>
        ))}
      </div>

      <Card>
        {isLoading ? (
          <Spinner />
        ) : data && data.length > 0 ? (
          <table className="w-full text-sm">
            <thead>
              <tr className="border-b border-slate-800 text-left text-xs uppercase text-slate-500">
                <th className="py-2 pr-4">#</th>
                <th className="py-2 pr-4">Player</th>
                <th className="py-2 pr-4">Descendants</th>
                <th className="py-2 pr-4">Longest lived</th>
                <th className="py-2 pr-4">Depth</th>
                <th className="py-2 pr-4">Diet</th>
              </tr>
            </thead>
            <tbody>
              {data.map((row, i) => (
                <tr
                  key={row.owner_id}
                  className={
                    "border-b border-slate-900 " +
                    (active.metric === "total_descendants" && i === 0 ? "bg-emerald-500/5" : "")
                  }
                >
                  <td className="py-2 pr-4 text-slate-500">{i + 1}</td>
                  <td className="py-2 pr-4 font-medium text-slate-200">{row.username}</td>
                  <td className="py-2 pr-4 text-slate-300">{row.total_descendants}</td>
                  <td className="py-2 pr-4 text-slate-300">{row.longest_lived_ticks}</td>
                  <td className="py-2 pr-4 text-slate-300">{row.generations_deep}</td>
                  <td className="py-2 pr-4">
                    {row.dominant_diet ? (
                      <Badge color={DIET_COLORS[row.dominant_diet]}>{row.dominant_diet}</Badge>
                    ) : (
                      "—"
                    )}
                  </td>
                </tr>
              ))}
            </tbody>
          </table>
        ) : (
          <p className="text-sm text-slate-500">
            No leaderboard snapshots yet — they are generated as the world runs.
          </p>
        )}
      </Card>
    </div>
  );
}
