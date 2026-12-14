"""Check the installed-format audio and command contract without using the encoder."""

import math
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

EXE = Path(sys.argv[1]).resolve()


def run(*options: str, code: int = 0) -> None:
    result = subprocess.run(
        [EXE, "tone", *options], check=False, capture_output=True, text=True, timeout=15
    )
    if result.returncode != code or (code and not result.stderr):
        raise AssertionError((options, code, result))


def verify_tone(root: Path) -> None:
    path = root / "reference 440.wav"
    run(
        "--frequency",
        "440",
        "--rate",
        "48000",
        "--frames",
        "48000",
        "--gain",
        "0.1",
        "--out",
        str(path),
    )
    with wave.open(str(path), "rb") as reader:
        assert reader.getparams()[:4] == (2, 2, 48000, 48000)
        raw = reader.readframes(48000)
    assert len(raw) == 192000
    pairs = list(struct.iter_unpack("<hh", raw))
    assert all(lft == rgt for lft, rgt in pairs)
    samples = [lft / 32768 for lft, _ in pairs]
    assert abs(max(map(abs, samples)) - 0.1) <= 1 / 32768
    # At exactly one second the 440 Hz bin is orthogonal to all other integer bins.
    # Check its sine component and bound the entire remaining signal by one PCM step.
    expected = [math.sin(math.tau * 440 * i / 48000) for i in range(48000)]
    projection = (
        2 * math.fsum(x * y for x, y in zip(samples, expected, strict=True)) / 48000
    )
    assert abs(projection - 0.1) <= 1 / 32768
    assert (
        max(abs(x - 0.1 * y) for x, y in zip(samples, expected, strict=True))
        <= 1 / 32768
    )

    odd = root / "odd.wav"
    run("--block-size", "113", "--duration", "1", "--out", str(odd))
    assert odd.read_bytes() == path.read_bytes()
    mono = root / "mono.wav"
    run(
        "--duration",
        "0.0003125",
        "--rate",
        "8000",
        "--channels",
        "1",
        "--out",
        str(mono),
    )
    with wave.open(str(mono), "rb") as reader:
        assert reader.getparams()[:4] == (1, 2, 8000, 3)


def verify_failures(root: Path) -> None:
    target = root / "new.wav"
    run(code=2)
    run("--out", code=2)
    for options, code in [
        (["--frequency", "24000"], 3),
        (["--frequency", "-440"], 3),
        (["--rate", "0"], 3),
        (["--block-size", "0"], 3),
        (["--channels", "3"], 3),
        (["--gain", "1.001"], 3),
        (["--duration", "1e300"], 3),
        (["--gain", "0.5abc"], 2),
        (["--gain", "inf"], 3),
        (["--duration", "nan"], 3),
        (["--frames", "0"], 3),
        (["--frames", "1073741815"], 3),
        (["--frames", "1", "--duration", "1"], 2),
        (["--rate", "48000", "--rate", "44100"], 2),
        (["--unknown", "1"], 2),
    ]:
        run(*options, "--out", str(target), code=code)
    assert not target.exists()
    run("--out", str(root / "missing" / "tone.wav"), code=4)
    target.write_bytes(b"keep")
    run("--out", str(target), code=4)
    assert target.read_bytes() == b"keep"
    assert not list(root.glob(".sonus-*.tmp"))


with tempfile.TemporaryDirectory() as directory:
    verify_tone(Path(directory))
    verify_failures(Path(directory))
