"""Cross-language genome contract test.

The same 80 bytes must decode to the same diploid traits in the Go engine and
this Python API. The shared fixture (testdata/golden_genome.json) is generated
from the Go side; the Go counterpart is engine/genome/golden_test.py's
TestGoldenVector. If these disagree, the wire format has diverged and the
engine/API integration is broken.
"""

from __future__ import annotations

import base64
import json
import pathlib

import pytest

from services import genome_service

_GOLDEN = pathlib.Path(__file__).resolve().parents[2] / "testdata" / "golden_genome.json"


@pytest.mark.skipif(not _GOLDEN.exists(), reason="golden fixture not generated")
def test_golden_vector_matches_engine():
    golden = json.loads(_GOLDEN.read_text())
    raw = base64.b64decode(golden["genome_b64"])
    genome_service.parse_genome(raw)  # valid strand

    # Homozygous expression: the strand with itself, exactly as the Go generator.
    traits = genome_service.express_diploid(raw, raw)

    for name, want in golden["traits"].items():
        got = traits[name]
        if isinstance(want, str):
            assert got == want, f"{name}: {got!r} != {want!r}"
        else:
            assert got == pytest.approx(want, abs=1e-9), f"{name}: {got} != {want}"
