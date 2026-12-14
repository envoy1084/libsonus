"""Check the machine-readable graph contract against real patch files."""

import json
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any

root = Path(__file__).resolve().parents[2]
tone = root / "examples/tone.sonus.json"


def run(
    path: Path, *options: str, code: int = 0, command: str = "validate"
) -> dict[str, Any]:
    result = subprocess.run(
        [sys.argv[1], command, path, *options, "--json"],
        capture_output=True,
        text=True,
        check=False,
        timeout=10,
    )
    assert result.returncode == code, result
    return dict(json.loads(result.stdout))


assert run(tone)["operations"] == 2
assert (
    run(tone, "--max-scratch", "4095", code=3)["diagnostics"][0]["code"]
    == "scratch_limit"
)
bad = run(root / "tests/fixtures/patches/invalid-connection.json", code=3)
assert bad["diagnostics"][0]["path"] == "/connections/0/to"
with tempfile.TemporaryDirectory() as folder:
    path = Path(folder) / "check.json"
    patch = json.loads(tone.read_text())
    patch["nodes"].append({**patch["nodes"][0], "id": "unused"})
    path.write_text(json.dumps(patch))
    assert run(path)["accepted"]
    strict = run(path, "--strict", code=3)
    assert strict["valid"] and not strict["accepted"] and strict["warnings"] == 1
    patch["connections"].append({"from": "unused.out", "to": "volume.in"})
    path.write_text(json.dumps(patch))
    issue = run(path, code=3)["diagnostics"][0]
    assert (
        issue["code"] == "multiple_input_drivers" and issue["endpoint"] == "volume.in"
    )

    plan = run(tone, "--plan", command="inspect")["plan"]
    assert [step["node"] for step in plan["steps"]] == ["oscillator", "volume"]
    assert plan["steps"][1]["inputs"][0]["slot"] == 0 and plan["output_slot"] == 1
    patch = json.loads(tone.read_text())
    patch["nodes"].reverse()
    path.write_text(json.dumps(patch))
    assert run(path, "--plan", command="inspect")["plan"] == plan
    patch["connections"][0]["from"] = "volume.out"
    path.write_text(json.dumps(patch))
    rejected = run(path, "--plan", command="inspect", code=3)
    assert "plan" not in rejected
    assert rejected["diagnostics"][-1]["cycle"] == ["volume.out -> volume.in"]

memory = run(tone, "--memory", command="inspect")["memory"]
assert memory["physical_buffers"] == 1 and memory["total_bytes"] == 4096
assert memory["saved_bytes"] == 4096 and memory["values"][-1]["pinned"]
unique = run(tone, "--memory", "--unique", "--block-size", "257", command="inspect")[
    "memory"
]
assert unique["total_bytes"] == 4352 and unique["plane_bytes"] == 1088
assert run(tone, "--block-size", "257", "--max-scratch", "2176")["accepted"]
assert (
    run(tone, "--block-size", "257", "--max-scratch", "2175", code=3)["scratch_bytes"]
    == 2176
)
