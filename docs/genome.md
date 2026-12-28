# From genome to traits

An entity's genome is DNA, not a list of trait values. The traits in
[How an entity behaves](behavior.md) come out of reading it, once, at birth.
The code is in [`genome/`](../genome).

A genome has two strands, one from each parent. A strand is a sequence of the
letters A, C, G and T. A random one has 600 letters; evolution can change that,
up to 2,000. As text, the two strands have a `/` between them.

## 1. Find the genes

A strand is read from left to right.

- A gene starts at `ATG`.
- It is read three letters, one *codon*, at a time.
- It ends at the first codon that is `TAA`, `TAG` or `TGA`, or at the end of the
  strand.
- The search for the next `ATG` continues from there.

Letters between genes do nothing.

## 2. Cut out the introns

Within a gene, everything from `GTAA` to the next `CAG`, both included, is an
intron. It is cut out before the codons are read, so it can even sit in the
middle of one. Without a `CAG` further on, `GTAA` is ordinary letters.

## 3. Translate the codons

Every codon pushes one trait one step up or down. The first two letters decide
which:

| | second A | second G | second C | second T |
| --- | --- | --- | --- | --- |
| **first A** | size + | size − | speed + | speed − |
| **first C** | vision + | vision − | food pull + | food pull − |
| **first G** | mate pull + | mate pull − | aggression + | aggression − |
| **first T** | fear + | fear − | mate energy + | mate energy − |

The third letter has no effect, except that it makes `TAA`, `TAG` and `TGA`
stop codons.

**Example.** `GG ATG AAC GTAATTTTCAG ACC AAT TGA CC`

- `GG` and `CC` are outside the gene.
- `GTAATTTTCAG` is an intron.
- `AAC` and `AAT` are size +, `ACC` is speed +. The gene gives size +2, speed +1.

## 4. Add up

The steps of all genes on both strands are added for each trait. The sum is
then squeezed into the trait's range:

```
trait = min + (max - min) / (1 + e^(-0.3 * sum))
```

| Sum | −10 | −5 | 0 | 5 | 10 |
| --- | --- | --- | --- | --- | --- |
| Part of the range | 5% | 18% | 50% | 82% | 95% |

So a trait no gene affects is in the middle, and near either end more steps
change little.

## Inheritance

A child gets one strand from each parent. The parent makes it by copying one of
its own strands and switching to the other one about every 300 letters. It
switches only where the same 12 letters occur once in both, so that a strand
with some letters added or lost still lines up. Strands with nothing in common,
such as those of random genomes, switch at the same position.

Then it mutates:

| Mutation | Chance | |
| --- | --- | --- |
| Substitution | 0.2% per letter | becomes another letter |
| Small insertion or deletion | 0.02% per letter | 1 to 3 letters |
| Doubling or loss of a segment | 2% per strand | up to 150 letters |

## What this makes possible

- **Silent mutations.** In random genomes, nearly half of the mutated strands change
  no trait: they hit a third letter, an intron or the space between genes.
- **Large jumps.** One letter added shifts every codon after it. One letter can
  also create or destroy a start, a stop or an intron.
- **Linked traits.** A gene usually affects several traits, so they are
  inherited together until a crossover or mutation separates them.
- **Extra copies.** A doubled gene pushes twice, and one copy is free to change.
- **Introns** come and go by mutation. In random genomes about 1 gene in 6 has
  one.

A longer genome costs nothing.
