"""Genome (de)serialization, diploid trait expression, validation, breeding.

The binary format is the variable-length, tag-based strand the Go engine uses
(engine/genome/genome.go). Each entity is diploid (two strands)::

    header: [0] version  [1] flags  [2..3] gene_count (uint16 BE)
    gene  : [0..1] gene_id (uint16 BE; 0 = intron/non-coding)
            [2]   flags (bit7 activation, bit6 crossover-suppress)
            [3]   payload_len
            [4..] payload

Genes are located by id, not position, so they can be duplicated, deleted, and
reordered (copy-number variation / evolvable length). A trait reads from the
payload of every gene carrying its locus id; copies aggregate within a strand,
then the two alleles combine by dominance — identical to the engine, pinned by
the cross-language golden vector (tests/test_golden.py).
"""

from __future__ import annotations

import math
import secrets
import struct
from dataclasses import dataclass, field
from functools import lru_cache

import yaml

from config import settings

HEADER = 4
GENE_HEADER = 4
INTRON_GENE_ID = 0
MAX_PAYLOAD = 255

GENE_ACTIVATION_FLAG = 0x80
GENE_SUPPRESS_FLAG = 0x40


# --------------------------------------------------------------------------- #
# Data structures
# --------------------------------------------------------------------------- #
@dataclass
class Gene:
    id: int
    flags: int = 0
    payload: bytes = b""

    @property
    def is_intron(self) -> bool:
        return self.id == INTRON_GENE_ID

    @property
    def activated(self) -> bool:
        return bool(self.flags & GENE_ACTIVATION_FLAG)

    @property
    def suppresses_crossover(self) -> bool:
        return bool(self.flags & GENE_SUPPRESS_FLAG)


@dataclass
class GenomeParsed:
    version: int
    genes: list[Gene]

    @property
    def gene_count(self) -> int:
        return len(self.genes)


@dataclass
class TraitDescriptor:
    name: str
    gene_id: int = 0
    byte_offset: int = 0
    bit_offset: int = 0
    bit_width: int = 8
    map_func: str = "linear"
    min: float = 0.0
    max: float = 0.0
    values: list[str] = field(default_factory=list)
    steps: list[float] = field(default_factory=list)
    dominance: str = "additive"
    tags: list[str] = field(default_factory=list)
    severity: str = ""
    dominance_type: str = ""

    def payload_len(self) -> int:
        return self.byte_offset + (self.bit_offset + self.bit_width + 7) // 8


@dataclass
class TraitValue:
    raw: float = 0.0
    enum: str = ""
    is_bool: bool = False

    def export(self):
        return self.enum if self.enum else self.raw


@dataclass
class ValidationResult:
    valid: bool
    error: str | None = None


# --------------------------------------------------------------------------- #
# Serialization
# --------------------------------------------------------------------------- #
def parse_genome(raw_bytes: bytes) -> GenomeParsed:
    """Validate a strand and return its parsed genes.

    Raises ``ValueError`` on a short header or a truncated gene (no silent trim),
    matching the Go engine's Parse.
    """
    if raw_bytes is None or len(raw_bytes) < HEADER:
        n = 0 if raw_bytes is None else len(raw_bytes)
        raise ValueError(f"genome shorter than header ({n} bytes)")
    version = raw_bytes[0]
    genes: list[Gene] = []
    pos = HEADER
    n = len(raw_bytes)
    while pos < n:
        if pos + GENE_HEADER > n:
            raise ValueError(f"truncated gene header at byte {pos}")
        gene_id = struct.unpack_from(">H", raw_bytes, pos)[0]
        flags = raw_bytes[pos + 2]
        plen = raw_bytes[pos + 3]
        start = pos + GENE_HEADER
        if start + plen > n:
            raise ValueError(f"truncated gene payload at byte {pos}")
        genes.append(Gene(id=gene_id, flags=flags, payload=raw_bytes[start : start + plen]))
        pos = start + plen
    return GenomeParsed(version=version, genes=genes)


def serialize_genome(genes: list[Gene], version: int | None = None) -> bytes:
    if version is None:
        version = settings.genome_version
    out = bytearray(HEADER)
    out[0] = version & 0xFF
    struct.pack_into(">H", out, 2, len(genes) & 0xFFFF)
    for g in genes:
        plen = min(len(g.payload), MAX_PAYLOAD)
        out += struct.pack(">H", g.id & 0xFFFF)
        out.append(g.flags & 0xFF)
        out.append(plen)
        out += g.payload[:plen]
    return bytes(out)


# --------------------------------------------------------------------------- #
# Bit extraction + trait mapping
# --------------------------------------------------------------------------- #
def extract_bits(data: bytes, byte_offset: int, bit_offset: int, bit_width: int) -> int:
    """Read ``bit_width`` bits MSB-first from a gene payload; OOB bits read 0."""
    if bit_width <= 0:
        return 0
    start_bit = byte_offset * 8 + bit_offset
    value = 0
    for i in range(bit_width):
        bp = start_bit + i
        byte_idx = bp // 8
        value <<= 1
        if 0 <= byte_idx < len(data):
            value |= (data[byte_idx] >> (7 - (bp % 8))) & 1
    return value


def _decode(desc: TraitDescriptor, raw: int) -> TraitValue:
    max_raw = (1 << desc.bit_width) - 1
    norm = (raw / max_raw) if max_raw > 0 else 0.0
    func = desc.map_func
    if func == "linear":
        return TraitValue(raw=desc.min + norm * (desc.max - desc.min))
    if func == "sigmoid":
        x = (norm * 2 - 1) * 6
        s = 1.0 / (1.0 + math.exp(-x))
        return TraitValue(raw=desc.min + s * (desc.max - desc.min))
    if func == "step":
        if not desc.steps:
            return TraitValue(raw=float(raw))
        idx = int(norm * len(desc.steps))
        if idx >= len(desc.steps):
            idx = len(desc.steps) - 1
        return TraitValue(raw=desc.steps[idx])
    if func == "enum":
        if not desc.values:
            return TraitValue(raw=float(raw))
        idx = raw % len(desc.values)
        return TraitValue(enum=desc.values[idx], raw=float(idx))
    if func == "bool":
        b = raw != 0
        return TraitValue(is_bool=b, raw=1.0 if b else 0.0)
    return TraitValue(raw=float(raw))


def _clamp_range(desc: TraitDescriptor, v: float) -> float:
    if desc.max <= desc.min:
        return v
    return min(desc.max, max(desc.min, v))


def _copy_values(desc: TraitDescriptor, genes: list[Gene]) -> list[TraitValue]:
    out = []
    for g in genes:
        if g.id == desc.gene_id:
            raw = extract_bits(g.payload, desc.byte_offset, desc.bit_offset, desc.bit_width)
            out.append(_decode(desc, raw))
    return out


def _allele_value(desc: TraitDescriptor, genes: list[Gene]) -> TraitValue:
    """Aggregate a locus's copies within one strand (copy-number variation)."""
    copies = _copy_values(desc, genes)
    if not copies:
        return _decode(desc, 0)
    if len(copies) == 1:
        return copies[0]
    if desc.map_func == "bool":
        return TraitValue(is_bool=any(c.is_bool for c in copies),
                          raw=1.0 if any(c.is_bool for c in copies) else 0.0)
    if desc.map_func == "enum":
        return copies[0]
    raws = [c.raw for c in copies]
    if desc.dominance == "dominant":
        return TraitValue(raw=max(raws))
    if desc.dominance == "recessive":
        return TraitValue(raw=min(raws))
    if desc.dominance == "additive":
        return TraitValue(raw=sum(raws))  # diploid combine clamps the total
    return TraitValue(raw=sum(raws) / len(raws))  # codominant: mean


def _combine(desc: TraitDescriptor, va: TraitValue, vb: TraitValue) -> TraitValue:
    func = desc.map_func
    if func == "bool":
        if desc.dominance == "recessive":
            b = va.is_bool and vb.is_bool
        else:
            b = va.is_bool or vb.is_bool
        return TraitValue(is_bool=b, raw=1.0 if b else 0.0)
    if func == "enum":
        if desc.dominance == "recessive":
            return vb
        if desc.dominance == "codominant":
            return va if va.raw <= vb.raw else vb
        return va
    if desc.dominance == "dominant":
        return TraitValue(raw=max(va.raw, vb.raw))
    if desc.dominance == "recessive":
        return TraitValue(raw=min(va.raw, vb.raw))
    if desc.dominance == "additive":
        return TraitValue(raw=_clamp_range(desc, va.raw + vb.raw))
    return TraitValue(raw=(va.raw + vb.raw) / 2)


def _allele_active(desc: TraitDescriptor, genes: list[Gene]) -> bool:
    for v in _copy_values(desc, genes):
        if desc.map_func == "bool":
            if v.is_bool:
                return True
        elif v.raw != 0:
            return True
    return False


def express_diploid(
    strand_a: bytes, strand_b: bytes, traits_config: list[TraitDescriptor] | None = None
) -> dict:
    if traits_config is None:
        traits_config = load_traits_config()
    genes_a = parse_genome(strand_a).genes
    genes_b = parse_genome(strand_b).genes
    out: dict = {}
    for desc in traits_config:
        out[desc.name] = _combine(
            desc, _allele_value(desc, genes_a), _allele_value(desc, genes_b)
        ).export()
    return out


def decode_traits(raw_bytes: bytes, traits_config: list[TraitDescriptor] | None = None) -> dict:
    """Traits a homozygous founder expresses (the strand paired with itself)."""
    parse_genome(raw_bytes)
    return express_diploid(raw_bytes, raw_bytes, traits_config)


# --------------------------------------------------------------------------- #
# Validation
# --------------------------------------------------------------------------- #
def validate_genome(raw_bytes: bytes, cfg=None) -> ValidationResult:
    if cfg is None:
        cfg = settings
    try:
        parsed = parse_genome(raw_bytes)
    except ValueError as exc:
        return ValidationResult(valid=False, error=f"malformed genome: {exc}")

    if parsed.gene_count > cfg.genome_max_genes:
        return ValidationResult(
            valid=False,
            error=f"too many genes: {parsed.gene_count} > {cfg.genome_max_genes}",
        )
    if len(raw_bytes) > cfg.genome_max_bytes:
        return ValidationResult(
            valid=False,
            error=f"genome too large: {len(raw_bytes)} > {cfg.genome_max_bytes} bytes",
        )

    traits_config = load_traits_config()
    dominant_lethals = sum(
        1
        for desc in traits_config
        if desc.dominance_type == "dominant_lethal" and _allele_active(desc, parsed.genes)
    )
    if dominant_lethals > cfg.max_dominant_lethals:
        return ValidationResult(
            valid=False,
            error=(
                f"too many dominant lethal genes: {dominant_lethals} "
                f"> {cfg.max_dominant_lethals}"
            ),
        )
    return ValidationResult(valid=True, error=None)


# --------------------------------------------------------------------------- #
# Generation + breeding
# --------------------------------------------------------------------------- #
def _coding_gene_specs() -> list[tuple[int, int]]:
    """(gene_id, payload_len) per distinct coding locus, sized to fit its traits."""
    order: list[int] = []
    max_len: dict[int, int] = {}
    for d in load_traits_config():
        if d.gene_id not in max_len:
            order.append(d.gene_id)
            max_len[d.gene_id] = 0
        max_len[d.gene_id] = max(max_len[d.gene_id], d.payload_len())
    return [(gid, max(1, max_len[gid])) for gid in order]


def _random_intron() -> Gene:
    n = 1 + secrets.randbelow(4)
    flags = 0
    if secrets.randbelow(10) < 3:
        flags |= GENE_ACTIVATION_FLAG
    if secrets.randbelow(10) < 2:
        flags |= GENE_SUPPRESS_FLAG
    return Gene(id=INTRON_GENE_ID, flags=flags, payload=secrets.token_bytes(n))


def generate_random_genome(_num_exon_blocks: int = 0) -> bytes:
    """Generate a random strand: one gene per coding locus + a few introns.

    The argument is accepted for backward compatibility and ignored.
    """
    genes = [Gene(id=gid, payload=secrets.token_bytes(plen)) for gid, plen in _coding_gene_specs()]
    for _ in range(1 + secrets.randbelow(3)):
        genes.append(_random_intron())
    secrets.SystemRandom().shuffle(genes)
    return serialize_genome(genes)


def crossover_genomes(genome_a: bytes, genome_b: bytes) -> bytes:
    """One recombined gamete from two strands (gene-walk; mirrors the engine).

    Randomness need not match the engine bit-for-bit, only the format does.
    """
    ga = parse_genome(genome_a).genes
    gb = parse_genome(genome_b).genes
    rng = secrets.SystemRandom()

    out: list[Gene] = []
    src = 0 if rng.random() < 0.5 else 1
    ia = ib = 0
    while ia < len(ga) or ib < len(gb):
        if src == 0 and ia < len(ga):
            gene = ga[ia]
            ia += 1
        elif src == 1 and ib < len(gb):
            gene = gb[ib]
            ib += 1
        else:
            src = 1 - src
            continue
        out.append(Gene(id=gene.id, flags=gene.flags, payload=bytes(gene.payload)))
        p = 0.3 * (0.1 if gene.suppresses_crossover else 1.0)
        if rng.random() < p:
            src = 1 - src
    return serialize_genome(out, parse_genome(genome_a).version)


def breed(parent_a: bytes, parent_b: bytes) -> tuple[bytes, bytes]:
    """Diploid child (strand_a, strand_b) from two haploid parents (homozygous)."""
    return crossover_genomes(parent_a, parent_a), crossover_genomes(parent_b, parent_b)


# --------------------------------------------------------------------------- #
# Traits config loading (shared traits.yaml)
# --------------------------------------------------------------------------- #
@lru_cache
def load_traits_raw() -> dict:
    with open(settings.traits_config_path) as fh:
        return yaml.safe_load(fh) or {}


@lru_cache
def load_traits_config() -> tuple[TraitDescriptor, ...]:
    data = load_traits_raw()
    descriptors: list[TraitDescriptor] = []
    for item in data.get("traits", []):
        descriptors.append(
            TraitDescriptor(
                name=item["name"],
                gene_id=item.get("gene_id", 0),
                byte_offset=item.get("byte_offset", 0),
                bit_offset=item.get("bit_offset", 0),
                bit_width=item.get("bit_width", 8),
                map_func=item.get("map_func", "linear"),
                min=float(item.get("min", 0.0)),
                max=float(item.get("max", 0.0)),
                values=list(item.get("values", []) or []),
                steps=[float(s) for s in (item.get("steps", []) or [])],
                dominance=item.get("dominance", "additive"),
                tags=list(item.get("tags", []) or []),
                severity=item.get("severity", "") or "",
                dominance_type=item.get("dominance_type", "") or "",
            )
        )
    return tuple(descriptors)
