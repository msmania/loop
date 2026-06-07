"""Genome routes.

- ``/genomes``  : authenticated CRUD over a user's saved genomes.
- ``/genome``   : public stateless tools (decode, random, crossover, config).
"""

from __future__ import annotations

import base64
import uuid

from fastapi import APIRouter, Depends, HTTPException, Response, status
from sqlalchemy import select
from sqlalchemy.ext.asyncio import AsyncSession

from config import settings
from db.postgres import get_session
from middleware.auth import get_current_user
from models.genome import Genome
from models.user import User
from schemas.genome import (
    GenomeCreate,
    GenomeCrossoverRequest,
    GenomeDecodeRequest,
    GenomeListItem,
    GenomeOut,
    GenomeRandomRequest,
    GenomeToolResult,
    TraitsDecodeResult,
)
from services import genome_service

# --------------------------------------------------------------------------- #
# /genomes — authenticated CRUD
# --------------------------------------------------------------------------- #
genomes_router = APIRouter(prefix="/genomes", tags=["genomes"])


@genomes_router.get("", response_model=list[GenomeListItem])
async def list_genomes(
    current: User = Depends(get_current_user),
    db: AsyncSession = Depends(get_session),
) -> list[GenomeListItem]:
    result = await db.execute(
        select(Genome).where(Genome.owner_id == current.id).order_by(Genome.created_at.desc())
    )
    return [GenomeListItem.model_validate(g) for g in result.scalars().all()]


@genomes_router.post("", response_model=GenomeOut, status_code=status.HTTP_201_CREATED)
async def create_genome(
    body: GenomeCreate,
    current: User = Depends(get_current_user),
    db: AsyncSession = Depends(get_session),
) -> GenomeOut:
    raw = body.raw  # base64-decoded by the schema layer

    validation = genome_service.validate_genome(raw, settings)
    if not validation.valid:
        raise HTTPException(status.HTTP_422_UNPROCESSABLE_ENTITY, validation.error)

    parsed = genome_service.parse_genome(raw)
    traits = genome_service.decode_traits(raw)

    genome = Genome(
        owner_id=current.id,
        name=body.name,
        description=body.description,
        raw_bytes=raw,
        genome_size=len(raw),
        gene_count=parsed.gene_count,
    )
    db.add(genome)
    await db.commit()
    await db.refresh(genome)

    out = GenomeOut.model_validate(genome)
    out.traits = traits
    return out


@genomes_router.get("/{genome_id}", response_model=GenomeOut)
async def get_genome(
    genome_id: uuid.UUID,
    current: User = Depends(get_current_user),
    db: AsyncSession = Depends(get_session),
) -> GenomeOut:
    genome = await db.get(Genome, genome_id)
    if genome is None or genome.owner_id != current.id:
        raise HTTPException(status.HTTP_404_NOT_FOUND, "genome not found")
    out = GenomeOut.model_validate(genome)
    out.traits = genome_service.decode_traits(genome.raw_bytes)
    return out


@genomes_router.delete(
    "/{genome_id}",
    status_code=status.HTTP_204_NO_CONTENT,
    response_class=Response,
)
async def delete_genome(
    genome_id: uuid.UUID,
    current: User = Depends(get_current_user),
    db: AsyncSession = Depends(get_session),
):
    genome = await db.get(Genome, genome_id)
    if genome is None or genome.owner_id != current.id:
        raise HTTPException(status.HTTP_404_NOT_FOUND, "genome not found")
    await db.delete(genome)
    await db.commit()
    return Response(status_code=status.HTTP_204_NO_CONTENT)


# --------------------------------------------------------------------------- #
# /genome — public stateless tools
# --------------------------------------------------------------------------- #
genome_router = APIRouter(prefix="/genome", tags=["genome-tools"])


@genome_router.post("/decode", response_model=TraitsDecodeResult)
async def decode(body: GenomeDecodeRequest) -> TraitsDecodeResult:
    try:
        traits = genome_service.decode_traits(body.raw)
    except ValueError as exc:
        raise HTTPException(status.HTTP_422_UNPROCESSABLE_ENTITY, f"malformed genome: {exc}")
    return TraitsDecodeResult(traits=traits)


@genome_router.post("/random", response_model=GenomeToolResult)
async def random_genome(body: GenomeRandomRequest | None = None) -> GenomeToolResult:
    num = body.num_exon_blocks if body else 3
    raw = genome_service.generate_random_genome(num)
    return GenomeToolResult(
        raw_bytes=base64.b64encode(raw).decode("ascii"),
        traits=genome_service.decode_traits(raw),
    )


@genome_router.post("/crossover", response_model=GenomeToolResult)
async def crossover(body: GenomeCrossoverRequest) -> GenomeToolResult:
    try:
        offspring = genome_service.crossover_genomes(body.a_bytes, body.b_bytes)
    except ValueError as exc:
        raise HTTPException(status.HTTP_422_UNPROCESSABLE_ENTITY, f"malformed genome: {exc}")
    return GenomeToolResult(
        raw_bytes=base64.b64encode(offspring).decode("ascii"),
        traits=genome_service.decode_traits(offspring),
    )


@genome_router.get("/traits-config")
async def traits_config() -> dict:
    # Cached in the service layer; not re-read from disk per request.
    return genome_service.load_traits_raw()
