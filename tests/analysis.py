"""Exercise the independent report with known PCM codes."""

import json
import math
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path
from typing import Any

here = Path(__file__).resolve().parent
fixture = json.loads((here / "fixtures/pcm16.json").read_text())
tool = here.parent / "tools/audio_report.py"


def measure(path: Path, invalid: bool = False) -> dict[str, Any]:
    proc = subprocess.run(
        [sys.executable, "-I", tool, path, "--json", "--tone", "12000"],
        capture_output=True,
        check=False,
        timeout=10,
    )
    if invalid:
        assert proc.returncode == 2 and not proc.stdout
        return {}
    assert proc.returncode == 0, proc.stderr
    return dict(json.loads(proc.stdout))


def write(path: Path, codes: list[int], channels: int = 1, width: int = 2) -> None:
    with wave.open(str(path), "wb") as out:
        out.setparams((channels, width, fixture["rate"], 0, "NONE", "NONE"))
        out.writeframes(struct.pack(f"<{len(codes)}h", *codes))


with tempfile.TemporaryDirectory() as folder:
    path = Path(folder) / "probe.wav"
    levels = {}
    for name, codes in fixture["mono_samples"].items():
        write(path, codes)
        report = measure(path)
        assert report["frames"] == len(codes) and report["channels"] == 1
        levels[name] = report["levels"][0]
    assert levels["empty"]["rms"] is None
    assert (
        levels["silence"]["silent_frames"] == 3
        and levels["silence"]["rms_dbfs"] is None
    )
    assert levels["impulse"]["rms"] == 0.25 and levels["negative"]["dc"] == -0.125
    assert levels["impulse"]["first_nonzero"] == levels["impulse"]["last_nonzero"] == 1
    assert levels["dc"]["dc"] == 0.25 and levels["dc"]["rail_samples"] == 0
    assert (
        levels["rails"]["rail_samples"] == 5
        and levels["rails"]["longest_rail_run"] == 3
    )
    assert levels["rails"]["peak"] == 1
    assert math.isclose(levels["cosine"]["tone_amplitude"], 0.5)
    write(path, [100, -100, -100, 100], 2)
    assert measure(path)["correlation"] == -1
    raw = path.read_bytes()
    for broken in [
        raw[:-1],
        raw[:40] + struct.pack("<I", 6) + raw[44:],
        raw[:4] + struct.pack("<I", 1000) + raw[8:],
    ]:
        path.write_bytes(broken)
        measure(path, True)
    write(path, [1, 2, 3], 3)
    measure(path, True)
    write(path, [0, 0], 1, 1)
    measure(path, True)
