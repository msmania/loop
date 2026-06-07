from __future__ import annotations

import base64

import pytest
from httpx import AsyncClient

from config import settings
from services import genome_service
from services.genome_service import (
    Gene,
    extract_bits,
    parse_genome,
    serialize_genome,
    validate_genome,
)


def _strand(*genes: Gene) -> bytes:
    return serialize_genome(list(genes))


def _size_gene(b: int) -> Gene:
    return Gene(id=1, payload=bytes([b]))  # gene_id 1 == "size" in traits.yaml


# ---- pure service tests ---------------------------------------------------- #
def test_parse_round_trip():
    raw = _strand(_size_gene(0x42), Gene(id=0, payload=b"\x01\x02"))
    parsed = parse_genome(raw)
    assert parsed.gene_count == 2
    assert parsed.genes[0].id == 1 and parsed.genes[0].payload == b"\x42"
    assert parsed.genes[1].is_intron


def test_parse_short_header():
    with pytest.raises(ValueError):
        parse_genome(b"\x01\x00")


def test_parse_truncated_gene():
    with pytest.raises(ValueError):
        parse_genome(bytes([1, 0, 0, 1, 0, 1, 0, 5, 0xAA]))  # payload runs past end


def test_extract_bits_msb_first():
    assert extract_bits(bytes([0b10110000]), 0, 0, 4) == 0b1011


def test_additive_is_sum_not_average():
    # gene_id 1 (size, additive). raw 0x80 -> ~0.552 each allele; homozygous sum
    # clamps to Max 1.0, proving additive sums rather than averaging.
    raw = _strand(_size_gene(0x80))
    assert genome_service.decode_traits(raw)["size"] == pytest.approx(1.0, abs=1e-6)


def test_copy_number_increases_expression():
    one = _strand(_size_gene(0x20))
    two = _strand(_size_gene(0x20), _size_gene(0x20))  # duplicated locus (CNV)
    v1 = genome_service.decode_traits(one)["size"]
    v2 = genome_service.decode_traits(two)["size"]
    assert v2 > v1


def test_deleted_locus_falls_back():
    empty = _strand(Gene(id=0, payload=b"\x00"))  # no size gene
    assert genome_service.decode_traits(empty)["size"] == pytest.approx(0.2, abs=1e-6)


def test_validate_ok():
    raw = genome_service.generate_random_genome()
    assert validate_genome(raw, settings).valid


def test_validate_too_many_genes(monkeypatch):
    monkeypatch.setattr(settings, "genome_max_genes", 2)
    raw = _strand(_size_gene(1), _size_gene(2), _size_gene(3))
    result = validate_genome(raw, settings)
    assert not result.valid and "genes" in result.error


def test_validate_too_many_dominant_lethals(monkeypatch):
    monkeypatch.setattr(settings, "max_dominant_lethals", 0)
    raw = _strand(Gene(id=11, payload=bytes([0x80])))  # gene_id 11 == lethal_dominant, bit set
    result = validate_genome(raw, settings)
    assert not result.valid and "lethal" in result.error


def test_crossover_and_breed():
    a = genome_service.generate_random_genome()
    b = genome_service.generate_random_genome()
    child = genome_service.crossover_genomes(a, b)
    parse_genome(child)  # valid
    sa, sb = genome_service.breed(a, b)
    parse_genome(sa)
    parse_genome(sb)


# ---- route tests ----------------------------------------------------------- #
@pytest.mark.asyncio
async def test_random_route(client: AsyncClient):
    resp = await client.post("/genome/random", json={"num_exon_blocks": 3})
    assert resp.status_code == 200
    body = resp.json()
    parse_genome(base64.b64decode(body["raw_bytes"]))
    assert "size" in body["traits"]


@pytest.mark.asyncio
async def test_decode_route_valid(client: AsyncClient, sample_genome_bytes: bytes):
    b64 = base64.b64encode(sample_genome_bytes).decode()
    resp = await client.post("/genome/decode", json={"raw_bytes": b64})
    assert resp.status_code == 200
    assert "traits" in resp.json()


@pytest.mark.asyncio
async def test_decode_route_invalid_base64(client: AsyncClient):
    resp = await client.post("/genome/decode", json={"raw_bytes": "!!!notb64!!!"})
    assert resp.status_code == 422


@pytest.mark.asyncio
async def test_decode_route_malformed_genome(client: AsyncClient):
    b64 = base64.b64encode(b"\x01\x00").decode()  # short header
    resp = await client.post("/genome/decode", json={"raw_bytes": b64})
    assert resp.status_code == 422


@pytest.mark.asyncio
async def test_create_genome_stores_gene_count(client: AsyncClient, auth_headers):
    raw = base64.b64encode(genome_service.generate_random_genome()).decode()
    resp = await client.post(
        "/genomes", headers=auth_headers, json={"name": "g", "raw_bytes": raw}
    )
    assert resp.status_code == 201, resp.text
    assert resp.json()["gene_count"] >= 1


@pytest.mark.asyncio
async def test_traits_config_route(client: AsyncClient):
    resp = await client.get("/genome/traits-config")
    assert resp.status_code == 200
    assert "traits" in resp.json()
