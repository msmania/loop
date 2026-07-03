import { useTraitsConfig } from "@/lib/hooks";
import { DIET_COLORS } from "@/lib/types";
import { Badge } from "./ui";

interface Props {
  traits: Record<string, unknown>;
  compact?: boolean;
}

// Renders decoded traits using the traits.yaml config for ranges + ordering.
export function TraitList({ traits, compact }: Props) {
  const { data: config } = useTraitsConfig();

  if (!traits || Object.keys(traits).length === 0) {
    return <p className="text-sm text-slate-500">No traits.</p>;
  }

  const descriptors = config?.traits ?? [];
  const order = new Map(descriptors.map((d, i) => [d.name, i]));
  const entries = Object.entries(traits).sort(
    (a, b) => (order.get(a[0]) ?? 999) - (order.get(b[0]) ?? 999),
  );

  return (
    <div className={compact ? "flex flex-col gap-1.5" : "flex flex-col gap-2"}>
      {entries.map(([name, value]) => {
        const desc = descriptors.find((d) => d.name === name);

        if (name === "diet" || typeof value === "string") {
          return (
            <Row key={name} name={name}>
              <Badge color={DIET_COLORS[String(value)]}>{String(value)}</Badge>
            </Row>
          );
        }

        const num = typeof value === "number" ? value : Number(value);

        // bool-ish traits (0/1) — show as flag.
        if (desc?.map_func === "bool") {
          return (
            <Row key={name} name={name}>
              <span className={num ? "text-red-400" : "text-slate-500"}>
                {num ? "present" : "absent"}
              </span>
            </Row>
          );
        }

        const min = desc?.min ?? 0;
        const max = desc?.max ?? 1;
        const pct = max > min ? Math.max(0, Math.min(1, (num - min) / (max - min))) : 0;
        return (
          <Row key={name} name={name}>
            <div className="flex flex-1 items-center gap-2">
              <div className="h-1.5 flex-1 overflow-hidden rounded-full bg-slate-800">
                <div
                  className="h-full rounded-full bg-emerald-500"
                  style={{ width: `${pct * 100}%` }}
                />
              </div>
              <span className="w-10 text-right tabular-nums text-slate-300">
                {num.toFixed(2)}
              </span>
            </div>
          </Row>
        );
      })}
    </div>
  );
}

function Row({ name, children }: { name: string; children: React.ReactNode }) {
  return (
    <div className="flex items-center gap-3 text-sm">
      <span className="w-32 shrink-0 text-slate-400">{name.replace(/_/g, " ")}</span>
      {children}
    </div>
  );
}
