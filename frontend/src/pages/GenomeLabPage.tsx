import { useState } from "react";
import { ApiError, api } from "@/lib/api";
import {
  crossoverGenomes,
  randomGenome,
  useCreateGenome,
  useDeleteGenome,
  useGenomes,
} from "@/lib/hooks";
import type { GenomeOut } from "@/lib/types";
import { Badge, Button, Card, ErrorText, Field, Input, PageTitle, Spinner } from "@/components/ui";
import { TraitList } from "@/components/TraitList";

interface Workbench {
  raw_bytes: string;
  traits: Record<string, unknown>;
}

export function GenomeLabPage() {
  const genomes = useGenomes();
  const createGenome = useCreateGenome();
  const deleteGenome = useDeleteGenome();

  const [bench, setBench] = useState<Workbench | null>(null);
  const [slotA, setSlotA] = useState<Workbench | null>(null);
  const [slotB, setSlotB] = useState<Workbench | null>(null);
  const [name, setName] = useState("");
  const [error, setError] = useState<string | null>(null);
  const [busy, setBusy] = useState(false);

  async function run<T>(fn: () => Promise<T>) {
    setError(null);
    setBusy(true);
    try {
      return await fn();
    } catch (err) {
      setError(err instanceof ApiError ? err.message : "Operation failed");
      return null;
    } finally {
      setBusy(false);
    }
  }

  async function randomize() {
    const r = await run(() => randomGenome());
    if (r) setBench({ raw_bytes: r.raw_bytes, traits: r.traits });
  }

  async function loadSaved(id: string) {
    const g = await run(() => api.get<GenomeOut>(`/genomes/${id}`));
    if (g) setBench({ raw_bytes: g.raw_bytes, traits: g.traits });
  }

  async function doCrossover() {
    if (!slotA || !slotB) return;
    const r = await run(() => crossoverGenomes(slotA.raw_bytes, slotB.raw_bytes));
    if (r) setBench({ raw_bytes: r.raw_bytes, traits: r.traits });
  }

  async function save() {
    if (!bench || !name.trim()) return;
    const ok = await run(() =>
      createGenome.mutateAsync({ name: name.trim(), raw_bytes: bench.raw_bytes }),
    );
    if (ok) setName("");
  }

  return (
    <div className="h-full overflow-y-auto p-4">
      <PageTitle
        title="Genome Lab"
        subtitle="Generate, recombine, and save genomes. Saved genomes power spawn pools."
      />

      <div className="grid grid-cols-1 gap-4 lg:grid-cols-[1fr_1.2fr]">
        {/* Saved genomes */}
        <Card>
          <h2 className="mb-3 text-sm font-semibold text-slate-200">Saved genomes</h2>
          {genomes.isLoading ? (
            <Spinner />
          ) : genomes.data && genomes.data.length > 0 ? (
            <ul className="flex flex-col gap-2">
              {genomes.data.map((g) => (
                <li
                  key={g.id}
                  className="flex items-center justify-between rounded-md bg-slate-800/40 px-3 py-2"
                >
                  <div>
                    <div className="text-sm text-slate-200">{g.name}</div>
                    <div className="text-xs text-slate-500">
                      {g.gene_count} genes · {g.genome_size} B
                    </div>
                  </div>
                  <div className="flex gap-1">
                    <Button variant="subtle" onClick={() => loadSaved(g.id)}>
                      Load
                    </Button>
                    <Button
                      variant="ghost"
                      onClick={() => deleteGenome.mutate(g.id)}
                      title="Delete"
                    >
                      🗑
                    </Button>
                  </div>
                </li>
              ))}
            </ul>
          ) : (
            <p className="text-sm text-slate-500">No genomes yet. Randomize one and save it.</p>
          )}
        </Card>

        {/* Workbench */}
        <div className="flex flex-col gap-4">
          <Card>
            <div className="mb-3 flex items-center justify-between">
              <h2 className="text-sm font-semibold text-slate-200">Workbench</h2>
              <div className="flex gap-2">
                <Button variant="subtle" onClick={randomize} disabled={busy}>
                  🎲 Randomize
                </Button>
              </div>
            </div>

            {bench ? (
              <>
                <TraitList traits={bench.traits} />
                <div className="mt-4 flex flex-wrap items-end gap-2">
                  <Button variant="ghost" onClick={() => setSlotA(bench)}>
                    Set as Parent A
                  </Button>
                  <Button variant="ghost" onClick={() => setSlotB(bench)}>
                    Set as Parent B
                  </Button>
                  <div className="flex flex-1 items-end gap-2">
                    <div className="flex-1">
                      <Field label="Save as">
                        <Input
                          value={name}
                          onChange={(e) => setName(e.target.value)}
                          placeholder="my-genome"
                          maxLength={64}
                        />
                      </Field>
                    </div>
                    <Button onClick={save} disabled={busy || !name.trim()}>
                      Save
                    </Button>
                  </div>
                </div>
              </>
            ) : (
              <p className="text-sm text-slate-500">
                Randomize a genome or load a saved one to inspect its traits.
              </p>
            )}
            <ErrorText>{error}</ErrorText>
          </Card>

          {/* Crossover */}
          <Card>
            <h2 className="mb-3 text-sm font-semibold text-slate-200">Crossover</h2>
            <div className="flex items-center gap-3">
              <ParentSlot label="A" filled={!!slotA} />
              <span className="text-slate-500">×</span>
              <ParentSlot label="B" filled={!!slotB} />
              <Button onClick={doCrossover} disabled={busy || !slotA || !slotB}>
                Breed →
              </Button>
            </div>
            <p className="mt-2 text-xs text-slate-500">
              Recombines two parents into one gamete and loads it into the workbench.
            </p>
          </Card>
        </div>
      </div>
    </div>
  );
}

function ParentSlot({ label, filled }: { label: string; filled: boolean }) {
  return (
    <div
      className={
        "flex h-12 w-24 items-center justify-center rounded-md border text-sm " +
        (filled
          ? "border-emerald-600 bg-emerald-500/10 text-emerald-300"
          : "border-dashed border-slate-700 text-slate-500")
      }
    >
      {filled ? <Badge color="#4ade80">Parent {label}</Badge> : `Parent ${label}`}
    </div>
  );
}
