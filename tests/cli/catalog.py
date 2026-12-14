"""Check what a client can learn before creating a processor."""

import json
import subprocess
import sys


def run(*args: str, code: int = 0) -> str:
    result = subprocess.run(
        [sys.argv[1], "catalog", *args],
        text=True,
        capture_output=True,
        check=False,
        timeout=10,
    )
    assert result.returncode == code and (
        not code or result.stderr and not result.stdout
    )
    return result.stdout


raw = run("--json")
assert raw == run("--json")
catalog = json.loads(raw)
assert catalog["schema_version"] == 1
gain, sine = catalog["nodes"]
assert gain["id"] == "sonus.effect.gain" and sine["id"] == "sonus.oscillator.sine"
assert [p["direction"] for p in gain["ports"]] == ["input", "output"]
assert gain["parameters"][0]["default"] == 1
assert json.loads(run("describe", sine["id"], "--json"))["nodes"] == [sine]
frequency, amplitude = sine["parameters"]
assert frequency["unit"] == "Hz" and frequency["default"] == 440
assert frequency["scale"] == "logarithmic" and not frequency["range"]["min_inclusive"]
assert (
    amplitude["default"] == 0.1
    and amplitude["update"] == "sample"
    and amplitude["automatable"]
    and frequency["automatable"]
)
assert "440 Hz" in run("describe", sine["id"])
assert gain["id"] in run()
run("describe", code=2)
run("describe", "bad.id", code=3)
