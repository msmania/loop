import { useWorldControl } from "@/lib/hooks";
import { Button } from "@/components/ui";
import type { LiveStatus } from "./useWorldSocket";

export function AdminControls({ status }: { status: LiveStatus }) {
  const { play, pause, reset, speed } = useWorldControl();
  const speeds = [1, 5, 15, 30, 60];

  return (
    <div className="flex flex-col gap-2">
      <div className="flex gap-2">
        <Button
          variant={status.running ? "subtle" : "primary"}
          onClick={() => play.mutate()}
          disabled={play.isPending}
        >
          ▶ Play
        </Button>
        <Button variant="ghost" onClick={() => pause.mutate()} disabled={pause.isPending}>
          ⏸ Pause
        </Button>
        <Button
          variant="danger"
          onClick={() => {
            if (confirm("Reset the world? All living entities will be marked dead.")) reset.mutate();
          }}
          disabled={reset.isPending}
        >
          ⟳ Reset
        </Button>
      </div>
      <div className="flex items-center gap-1">
        <span className="mr-1 text-xs uppercase tracking-wide text-slate-400">Speed</span>
        {speeds.map((s) => (
          <button
            key={s}
            onClick={() => speed.mutate(s)}
            className={
              "rounded px-2 py-1 text-xs transition-colors " +
              (Math.round(status.tickRate) === s
                ? "bg-emerald-500 text-slate-950"
                : "bg-slate-800 text-slate-300 hover:bg-slate-700")
            }
          >
            {s}×
          </button>
        ))}
      </div>
    </div>
  );
}
