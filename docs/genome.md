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

Each codon adds one amino acid to a chain, the *protein*, by the genetic code
that living things use. There are 20 amino acids. Most have several codons,
which often differ only in the third letter. `ATG` itself is methionine, so every
protein starts with `M`; a stop codon adds nothing.

**Example.** `GG ATG AAC GTAATTTTCAG CTC GAT TGA CC`

- `GG` and `CC` are outside the gene.
- `GTAATTTTCAG` is an intron.
- `ATG`, `AAC`, `CTC`, `GAT` give the protein `MNLD`.

## 4. Fold the protein

The chain folds on a square grid, the same way every time. Amino acids are placed one after the other,
each beside the one before, in the cell where it sticks best to those already
there. Before one is placed, the best places for it and the next three are
tried together. Two amino acids side by side have this energy, where less is
better:

```
energy = -0.1 - 2.25 * a1 * a2 + charge1 * charge2
```

- `a` is how much it avoids water, from 0 to 1. `I`, `V`, `L`, `F`, `C`, `M` and
  `A` do, in this order, and attract each other.
- `charge` is +1 for `K` and `R`, −1 for `D` and `E`, and 0 for the others.
  Opposite charges attract and equal ones repel.

A loose fold is unstable and hardly works. With `e` the total energy divided by
the length of the chain:

```
stability = 1 / (1 + e^(8 * (e + 0.45)))
```

A chain that runs into a dead end has stability 0. In random genomes, about 1
protein in 15 is more than 50% stable.

## 5. Read the pocket

The *pocket* is the empty cell with the most amino acids around it, up to eight.
Like the active site of an enzyme, it is what the protein works with. The rest
of the chain only holds it in shape.

Five properties of the amino acids around it matter. All are measured values
from the literature, listed in [`fold.go`](../genome/fold.go) and scaled so that
the 20 have a mean of 0 and a deviation of 1. Each property pushes two traits:

| Property | Sum of all | Lower right minus upper left |
| --- | --- | --- |
| volume | size | food pull |
| avoiding water | speed | fear |
| found in sheets | vision | mate pull |
| charge | digestion | aggression |
| found in helices | metabolism | mate energy |

"Upper left" is the row above the pocket and the cell to its left; "lower right"
is the other half.

An amino acid counts by how much it differs from the average of its chain. So a
chain of only `I`, which folds best of all, does nothing. The result is
multiplied by the stability.

## 6. Add up

The effects of all proteins of both strands are added for each trait. The sum is
then squeezed into the trait's range:

```
trait = min + (max - min) / (1 + e^(-0.3 * (sum - middle)))
```

| Sum − middle | −10 | −5 | 0 | 5 | 10 |
| --- | --- | --- | --- | --- | --- |
| Part of the range | 5% | 18% | 50% | 82% | 95% |

`middle` is 0 for most traits, so one that no protein affects is in the middle.
It is 8 for digestion and metabolism. Those are better the higher they are,
in any field, and without good genes an entity has almost the least.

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

- **Good genes are rare.** Tested on digestion with random chains of 30: 1 in 100
  has an effect above 1.5, and 1 in 10,000 above 3.4. Evolving a chain for that
  alone reached almost 16.
- **The better, the harder to improve.** In the same test, changing one amino acid
  of a protein with an effect of 2 to 4 made it better 6% of the time and worse
  74%. At 10 to 12, it was 0.5% and 93%. So a good gene is lost unless selection
  keeps it.
- **No recipe.** What makes a strong pocket often makes a loose fold: equal
  charges around it repel each other. Many different chains solve this. A program
  can search for them, but they cannot be read off the rules.
- **Silent mutations.** In random genomes, almost half of the mutated strands change
  no trait: they hit an intron, the space between genes or a letter that does not
  change the amino acid.
- **Large jumps.** One letter added shifts every codon after it. One letter can
  also create or destroy a start, a stop or an intron, or fold a chain differently.
- **Linked traits.** A protein affects all traits at least a little, so a gene that
  is good for one can be bad for another.
- **Extra copies.** A doubled gene pushes twice, and one copy is free to change.
- **Introns** come and go by mutation. In random genomes about 1 gene in 6 has
  one.

A longer genome costs nothing.

On the page, click an entity to see its genome, and a gene to see its protein.
