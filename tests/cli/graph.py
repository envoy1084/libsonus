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


def verify_text_inspection() -> None:
    movement = root / "examples/vibrato.sonus.json"
    report = subprocess.check_output(
        [
            sys.argv[1],
            "inspect",
            movement,
            "--plan",
            "--memory",
            "--controls",
            "--frame",
            "2400",
        ],
        text=True,
        timeout=10,
    )
    assert "oscillator.frequency" in report and '"effective": 446' in report
    assert (
        "input 0 <- slot 0" in report and "volume1  offset 0  pinned output" in report
    )
    assert (
        "unique  20480 bytes, saved  8192 bytes" in report
        and "last read at slot 1" in report
    )
    steps = subprocess.check_output(
        [sys.argv[1], "inspect", root / "examples/stepped-gain.sonus.json", "--plan"],
        text=True,
        timeout=10,
    )
    assert "Frame 12000, volume1 parameter 0 = 0.8" in steps
    for flags in [
        ["--plan", "--frame", "9"],
        ["--controls", "--frame", "-1"],
        ["--plan", "--macro", "missing-value"],
        ["--plan", "--max-scratch", "-1"],
        ["--plan", "--block-size", "1.5"],
        ["--memory", "--memory"],
    ]:
        result = subprocess.run(
            [sys.argv[1], "inspect", movement, *flags],
            check=False,
            capture_output=True,
            timeout=10,
        )
        assert result.returncode == 2 and not result.stdout and result.stderr, flags


def verify_patch_diagnostics(directory: Path) -> None:
    candidate = directory / "controls.json"
    assert run(candidate, code=4)["diagnostics"][0]["code"] == "io"
    for field, entries, suffix in [
        ("controls", {}, ""),
        ("controls", [None], "/0"),
        ("controls", [{"id": "x"}], "/0/type"),
        ("controls", [{"id": "x", "type": "unknown"}], "/0/type"),
        ("controls", [{"id": "x", "type": "triangle", "value": 0}], "/0/value"),
        ("controls", [{"id": "x", "type": "constant", "rate": 1}], "/0/rate"),
        ("controls", [{"id": "x", "type": "sample_hold"}], "/0/period"),
        ("controls", [{"id": "x", "type": "sample_hold", "period": 1.5}], "/0/period"),
        ("controls", [{"id": "x", "type": "sine", "speed": 2}], "/0/speed"),
        ("macros", [{"id": "two words"}], "/0/id"),
        ("macros", [{"id": "x", "value": "loud"}], "/0/value"),
        ("macros", [{"id": "x", "label": 5}], "/0/label"),
        ("routes", [{"mode": "add", "minimum": 0}], "/0/mapping"),
        ("routes", [{"mode": "replace", "depth": 1}], "/0/mode"),
        ("routes", [{"id": "x", "source": "s"}], "/0/target"),
    ]:
        candidate.write_text(
            json.dumps({**json.loads(tone.read_text()), field: entries})
        )
        issue = run(candidate, code=3)["diagnostics"][0]
        assert (issue["code"], issue["path"]) == (
            "invalid_field",
            f"/{field}{suffix}",
        ), issue

    patch = json.loads(tone.read_text())
    patch["connections"][0]["from"] = "volume.out"
    candidate.write_text(json.dumps(patch))
    text = subprocess.run(
        [sys.argv[1], "validate", candidate],
        check=False,
        capture_output=True,
        text=True,
        timeout=10,
    )
    assert text.returncode == 3 and "volume.out -> volume.in" in text.stdout


def verify_graph_edit_errors(directory: Path) -> None:
    candidate = directory / "edited.json"
    template = json.loads(tone.read_text())
    osc, gain = template["nodes"]
    lane = {"id": "fade", "node": "volume", "parameter": "gain", "points": []}
    event = {"frame": "1", "node": "volume", "parameter": "gain", "value": 0.5}
    cases: list[tuple[dict[str, object], str, str]] = [
        ({"version": 1}, "unsupported_version", "/version"),
        ({"seed": "01"}, "invalid_number", "/seed"),
        ({"channels": -1}, "invalid_number", "/channels"),
        ({"metadata": []}, "invalid_field", "/metadata"),
        ({"connections": {}}, "invalid_field", "/connections"),
        ({"nodes": [None]}, "invalid_field", "/nodes/0"),
        ({"nodes": [{**osc, "id": "bad id"}]}, "invalid_field", "/nodes/0/id"),
        ({"nodes": [{**osc, "parameters": 0}]}, "invalid_field", "/nodes/0/parameters"),
        (
            {"nodes": [{**osc, "parameters": {"amplitude": 2}}]},
            "invalid_parameter",
            "/nodes/0/parameters/amplitude",
        ),
        ({"output": "missing.out"}, "invalid_endpoint", "/output"),
        ({"output": 1}, "invalid_field", "/output"),
        ({"channels": 3}, "invalid_field", "/channels"),
        ({"sample_rate": 0}, "invalid_field", "/sample_rate"),
        ({"nodes": []}, "invalid_field", "/nodes"),
        ({"nodes": [osc, osc]}, "duplicate_node", "/nodes/1/id"),
        (
            {"nodes": [{**osc, "version": 1}, gain]},
            "unsupported_revision",
            "/nodes/0/version",
        ),
        (
            {"nodes": [{**osc, "type": "custom.missing"}, gain]},
            "unknown_processor",
            "/nodes/0/type",
        ),
        (
            {"nodes": [osc, {**gain, "parameters": {"volume": 1}}]},
            "unknown_parameter",
            "/nodes/1/parameters/volume",
        ),
        ({"connections": []}, "missing_input", "/nodes/1"),
        (
            {"connections": template["connections"] * 2},
            "duplicate_connection",
            "/connections/1/to",
        ),
        (
            {"extensions": {"unnamespaced": {}}},
            "invalid_field",
            "/extensions/unnamespaced",
        ),
        ({"automation": {}}, "invalid_field", "/automation"),
        ({"events": {}}, "invalid_field", "/events"),
        ({"events": [{**event, "node": "bad id"}]}, "invalid_field", "/events/0/node"),
        (
            {"events": [{**event, "parameter": "bad id"}]},
            "invalid_field",
            "/events/0/parameter",
        ),
        ({"events": [{**event, "value": False}]}, "invalid_number", "/events/0/value"),
        (
            {"events": [{**event, "smoothing": {"mode": "spline", "frames": 10}}]},
            "invalid_field",
            "/events/0/smoothing/mode",
        ),
        ({"automation": [lane]}, "invalid_field", "/automation/0/points"),
        (
            {"automation": [{**lane, "id": "bad id"}]},
            "invalid_field",
            "/automation/0/id",
        ),
        (
            {"automation": [{**lane, "points": [{"value": "silent", "frame": "0"}]}]},
            "invalid_number",
            "/automation/0/points/0/value",
        ),
        (
            {
                "automation": [
                    {**lane, "points": [{"value": 1, "frame": "0", "curve": "spline"}]}
                ]
            },
            "invalid_field",
            "/automation/0/points/0/curve",
        ),
    ]
    for changes, code, path in cases:
        candidate.write_text(json.dumps({**template, **changes}))
        issue = run(candidate, code=3)["diagnostics"][0]
        assert (issue["code"], issue["path"]) == (code, path), issue


def verify_control_ownership(directory: Path) -> None:
    candidate = directory / "conflict.json"
    template = json.loads((root / "examples/macro.sonus.json").read_text())
    pitch = template["routes"][0]
    cases: list[tuple[dict[str, object], str, str]] = [
        ({"macros": [{"id": "oscillator"}]}, "invalid_field", "/macros/0/id"),
        (
            {"macros": [{"id": "intensity", "minimum": 1, "maximum": 1}]},
            "invalid_parameter",
            "/macros/0",
        ),
        (
            {"controls": [{"id": "motion", "type": "sine", "rate": 24000}]},
            "invalid_parameter",
            "/controls/0",
        ),
        ({"routes": [pitch, pitch]}, "invalid_field", "/routes/1"),
        (
            {"routes": [pitch, {**pitch, "id": "again"}]},
            "unsupported_update",
            "/routes/1/target",
        ),
        (
            {
                "routes": [
                    pitch,
                    {
                        "id": "detune",
                        "source": "movement",
                        "target": "oscillator.frequency",
                        "policy": "clamp",
                    },
                ]
            },
            "unsupported_update",
            "/routes/1/target",
        ),
        ({"routes": [{**pitch, "minimum": 0}]}, "invalid_field", "/routes/0"),
        (
            {"routes": [{**pitch, "target": "unknown"}]},
            "invalid_field",
            "/routes/0/target",
        ),
    ]
    for changes, code, path in cases:
        candidate.write_text(json.dumps({**template, **changes}))
        issue = run(candidate, code=3)["diagnostics"][0]
        assert (issue["code"], issue["path"]) == (code, path), issue


verify_text_inspection()
with tempfile.TemporaryDirectory() as directory:
    verify_patch_diagnostics(Path(directory))
    verify_graph_edit_errors(Path(directory))
    verify_control_ownership(Path(directory))
