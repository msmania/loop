from __future__ import annotations

import base64
import binascii
import uuid
from datetime import datetime

from pydantic import BaseModel, ConfigDict, Field, field_serializer, field_validator


def _decode_b64(value: str) -> bytes:
    try:
        return base64.b64decode(value, validate=True)
    except (binascii.Error, ValueError) as exc:
        raise ValueError(f"invalid base64: {exc}") from exc


# Bound request size: base64 of the max strand (genome_max_bytes=4096) is ~5462
# chars; cap above that. validate_genome enforces the exact byte cap.
_MAX_B64 = 6000


class _B64Input(BaseModel):
    """Base for requests carrying a base64 ``raw_bytes`` field."""

    raw_bytes: str = Field(max_length=_MAX_B64)

    @field_validator("raw_bytes")
    @classmethod
    def _validate_b64(cls, v: str) -> str:
        _decode_b64(v)  # raises if invalid
        return v

    @property
    def raw(self) -> bytes:
        return _decode_b64(self.raw_bytes)


class GenomeCreate(_B64Input):
    name: str = Field(min_length=1, max_length=64)
    description: str | None = None


class GenomeDecodeRequest(_B64Input):
    pass


class GenomeCrossoverRequest(BaseModel):
    genome_a: str = Field(max_length=_MAX_B64)
    genome_b: str = Field(max_length=_MAX_B64)

    @field_validator("genome_a", "genome_b")
    @classmethod
    def _validate_b64(cls, v: str) -> str:
        _decode_b64(v)
        return v

    @property
    def a_bytes(self) -> bytes:
        return _decode_b64(self.genome_a)

    @property
    def b_bytes(self) -> bytes:
        return _decode_b64(self.genome_b)


class GenomeRandomRequest(BaseModel):
    num_exon_blocks: int = Field(default=3, ge=1, le=8)


class GenomeOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    id: uuid.UUID
    owner_id: uuid.UUID | None
    name: str
    description: str | None
    raw_bytes: bytes
    genome_size: int
    gene_count: int
    traits: dict = Field(default_factory=dict)
    created_at: datetime

    @field_serializer("raw_bytes")
    def _serialize_raw(self, value: bytes, _info) -> str:
        return base64.b64encode(value).decode("ascii")


class GenomeListItem(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    id: uuid.UUID
    name: str
    genome_size: int
    gene_count: int
    created_at: datetime


class GenomeToolResult(BaseModel):
    """Result for /genome/random and /genome/crossover."""

    raw_bytes: str
    traits: dict


class TraitsDecodeResult(BaseModel):
    traits: dict
