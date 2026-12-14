"""Verify patch export against an independent PCM decoder and analytic sine."""

import json
import math
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path
from typing import Any

exe = sys.argv[1]
examples = Path(__file__).resolve().parents[2] / "examples"
gain = examples / "gain.sonus.json"


def render(source: Path, target: Path, *options: str, code: int = 0) -> dict[str, Any]:
    result = subprocess.run(
        [exe, "render", source, "--out", target, *options, "--json"],
        check=False,
        capture_output=True,
        text=True,
        timeout=20,
    )
    assert result.returncode == code, result
    report = json.loads(result.stdout)
    assert report["success"] == (code == 0)
    if code:
        assert report["error"]["code"] and report["error"]["message"]
    return dict(report)


def verify_blocks(root: Path) -> None:
    frames = 48001
    reference = root / "1.wav"
    for size in (1, 64, 257):
        path = root / f"{size}.wav"
        result = render(gain, path, "--frames", str(frames), "--block-size", str(size))
        assert result["seed"] == "18446744073709551615"
        assert result["schema_version"] == 0 and result["engine_version"] == "0.0.1"
        assert result["render"] == {
            "frames": frames,
            "blocks": math.ceil(frames / size),
            "last_block_frames": frames % size or size,
            "duration_seconds": frames / 48000,
            "block_capacity": size,
        }
        assert path.read_bytes() == reference.read_bytes()
        with wave.open(str(path), "rb") as reader:
            assert reader.getparams()[:4] == (2, 2, 48000, frames)
            pcm = struct.unpack(f"<{2 * frames}h", reader.readframes(frames))
        assert pcm[::2] == pcm[1::2]
        for i, sample in enumerate(pcm[::2]):
            assert abs(sample - round(8192 * math.sin(math.tau * 440 * i / 48000))) <= 1
        audio = result["audio"]
        assert audio["peak"] == max(pcm) / 32768 == 0.25
        assert math.isclose(audio["peak_dbfs"], 20 * math.log10(0.25))
        rms = math.sqrt(sum(x * x for x in pcm) / len(pcm)) / 32768
        assert abs(audio["rms"] - rms) < 1 / 32768
        assert audio["channels"] == [{"peak": 0.25, "rms": audio["rms"]}] * 2

    chain = examples / "gain-chain.sonus.json"
    reused = render(chain, root / "reuse.wav", "--frames", str(frames))
    unique = render(chain, root / "unique.wav", "--frames", str(frames), "--unique")
    assert reused["graph"]["scratch_bytes"] < unique["graph"]["scratch_bytes"]
    assert (
        (root / "reuse.wav").read_bytes()
        == (root / "unique.wav").read_bytes()
        == reference.read_bytes()
    )
    source = json.loads(gain.read_text())
    source["nodes"].pop()
    source.update(connections=[], output="oscillator.out")
    patch = root / "source.json"
    patch.write_text(json.dumps(source))
    unity = render(patch, root / "unity.wav")
    assert unity["audio"]["peak"] == 2 * reused["audio"]["peak"]
    tone = root / "tone.wav"
    subprocess.run(
        [exe, "tone", "--gain", "0.5", "--out", tone], check=True, timeout=10
    )
    assert tone.read_bytes() == (root / "unity.wav").read_bytes()


def verify_levels(root: Path) -> None:
    silence = root / "silence.wav"
    quiet = render(examples / "silence.sonus.json", silence)
    assert quiet["audio"]["peak_dbfs"] is None and quiet["audio"]["rms"] == 0
    assert silence.read_bytes()[44:] == bytes(48000 * 4)
    source = json.loads(gain.read_text())
    source.update(channels=1, sample_rate=8000)
    source["nodes"][0]["parameters"]["frequency"] = 2000
    source["nodes"][1]["parameters"]["gain"] = 4
    patch = root / "loud.json"
    patch.write_text(json.dumps(source))
    target = root / "loud.wav"
    loud = render(patch, target, "--duration", "0.0003125")
    assert loud["audio"]["peak"] == 2 and loud["audio"]["clipped_samples"] == 1
    with wave.open(str(target), "rb") as reader:
        assert reader.getparams()[:4] == (1, 2, 8000, 3)
        assert struct.unpack("<hhh", reader.readframes(3)) == (0, 32767, 0)
    for i in range(70):
        name = f"boost{i}"
        source["nodes"].append({**source["nodes"][1], "id": name})
        source["connections"].append({"from": source["output"], "to": name + ".in"})
        source["output"] = name + ".out"
    patch.write_text(json.dumps(source))
    overflow = root / "overflow.wav"
    assert render(patch, overflow, code=3)["error"]["code"] == "nonfinite"
    assert not overflow.exists()


def verify_failures(root: Path) -> None:
    target = root / "new.wav"
    for flags, code in [
        (["--duration", "1", "--frames", "2"], 2),
        (["--rate", "44100"], 2),
        (["--unique", "--unique"], 2),
        (["--block-size", "3x"], 2),
        (["--frames"], 2),
        (["--duration", "nan"], 3),
        (["--frames", "0"], 3),
        (["--frames", "1073741815"], 3),
        (["--max-scratch", "4095"], 3),
    ]:
        render(gain, target, *flags, code=code)
    patch = root / "invalid.json"
    render(patch, target, code=4)
    render(gain, root / "missing" / "test.wav", code=4)
    source = json.loads(gain.read_text())
    source["nodes"].append({**source["nodes"][0], "id": "unused"})
    patch.write_text(json.dumps(source))
    strict = render(patch, target, "--strict", code=3)
    assert strict["graph"]["valid"] and not strict["graph"]["accepted"]
    assert not target.exists()
    assert render(patch, target)["graph"]["warnings"] == 1
    before = target.read_bytes()
    render(gain, target, code=4)
    source["connections"][0]["from"] = source["output"]
    patch.write_text(json.dumps(source))
    bad = render(patch, target, code=3)
    assert any(d.get("cycle") for d in bad["graph"]["diagnostics"])
    patch.write_text("{")
    assert render(patch, target, code=3)["graph"]["errors"] == 1
    assert target.read_bytes() == before and not list(root.glob(".sonus-*.tmp"))


def verify_timeline(root: Path) -> None:
    source = examples / "stepped-gain.sonus.json"
    path = root / "steps.wav"
    report = render(source, path, "--block-size", "48000")
    assert report["timeline"] == {
        "scheduled_events": 4,
        "applied_events": 4,
        "pending_events": 0,
        "processing_splits": 3,
    }
    other = root / "sliced.wav"
    render(source, other, "--block-size", "257", "--unique")
    assert path.read_bytes() == other.read_bytes()
    with wave.open(str(path), "rb") as reader:
        samples = struct.unpack("<96000h", reader.readframes(48000))[::2]
        for i, g in enumerate([0.1, 0.8, 0.3, 0.0]):
            assert (
                abs(max(samples[i * 12000 : (i + 1) * 12000]) - round(16384 * g)) <= 1
            )
    patch = json.loads(source.read_text())
    bad = root / "bad-event.json"
    for field, value in [
        ("frame", -1),
        ("frame", "18446744073709551615"),
        ("node", "missing"),
        ("value", 5),
    ]:
        patch["events"][0][field] = value
        bad.write_text(json.dumps(patch))
        result = render(bad, root / "bad.wav", code=3)
        assert result["graph"]["diagnostics"][0]["path"] == "/events/0/" + field
        patch = json.loads(source.read_text())
    assert not (root / "bad.wav").exists()


def verify_transport(root: Path) -> None:
    trace = json.loads(
        (examples.parent / "tests/fixtures/timeline/transport-trace.json").read_text()
    )
    source = examples / "seeded-pattern.sonus.json"
    full = root / "full.wav"
    render(source, full)
    with wave.open(str(full), "rb") as reader:
        original = reader.readframes(48000)
    section = root / "section.wav"
    report = render(
        source,
        section,
        "--start-frame",
        "5997",
        "--frames",
        "6001",
        "--block-size",
        "17",
    )
    assert report["transport"]["project_frame"] == "11998"
    assert report["timeline"]["applied_events"] == 2
    assert section.read_bytes()[44:] == original[5997 * 4 : 11998 * 4]
    for capacity in ("1", "19"):
        path = root / f"loop-{capacity}.wav"
        loop = render(
            source,
            path,
            "--loop-start",
            str(trace["loop_start"]),
            "--loop-end",
            str(trace["loop_end"]),
            "--frames",
            "19",
            "--block-size",
            capacity,
        )
        assert loop["transport"]["wraps"] == trace["wraps"]
        assert loop["transport"]["project_frame"] == str(trace["next_project_frame"])
        assert path.read_bytes()[44:] == b"".join(
            original[i * 4 : i * 4 + 4] for i in trace["frames"]
        )
    bad = root / "rejected.wav"
    render(source, bad, "--loop-start", "0", code=2)
    render(source, bad, "--loop-start", "8", "--loop-end", "8", code=3)
    render(
        source,
        bad,
        "--start-frame",
        "10",
        "--loop-start",
        "3",
        "--loop-end",
        "10",
        code=3,
    )
    render(source, bad, "--start-frame", "18446744073709551615", code=3)
    render(
        source,
        bad,
        "--loop-start",
        "0",
        "--loop-end",
        "1",
        "--block-size",
        "4097",
        code=3,
    )
    assert not bad.exists() and not list(root.glob(".sonus-*.tmp"))


def verify_automation(root: Path) -> None:
    source = examples / "pitch-sweep.sonus.json"
    ref = root / "sweep128.wav"
    for capacity in (128, 17, 1, 64, 257):
        out = root / f"sweep{capacity}.wav"
        render(source, out, "--block-size", str(capacity))
        assert out.read_bytes() == ref.read_bytes()
    pcm = ref.read_bytes()[44:]
    phase = 0.0
    for i, sample in enumerate(struct.unpack("<96000h", pcm)[::2]):
        gain = 0.5 * min(1, i / 12000, (47999 - i) / 11999)
        assert abs(sample - round(16384 * gain * math.sin(phase * math.tau))) <= 1
        phase += 100 * 16 ** (i / 47999) / 48000
    section = root / "sweep-loop.wav"
    render(
        source,
        section,
        "--frames",
        "340",
        "--loop-start",
        "14999",
        "--loop-end",
        "15169",
    )
    assert section.read_bytes()[44:] == pcm[14999 * 4 : 15169 * 4] * 2


def verify_modulation(root: Path) -> None:
    # Closed-form sum of the 5 Hz pitch increments before sample n.
    vibrato = root / "vibrato.wav"
    render(examples / "vibrato.sonus.json", vibrato, "--block-size", "257")
    angle = math.pi * 5 / 48000
    for n, sample in enumerate(
        struct.unpack("<96000h", vibrato.read_bytes()[44:])[::2]
    ):
        wobble = math.sin(n * angle) * math.sin((n - 1) * angle) / math.sin(angle)
        phase = math.tau * (440 * n + 6 * wobble) / 48000
        envelope = min(1, n / 12000, (47999 - n) / 11999)
        assert abs(sample - round(8192 * envelope * math.sin(phase))) <= 1, (n, sample)

    source = examples / "seeded-modulation.sonus.json"
    reference = root / "held.wav"
    render(source, reference, "--block-size", "1")
    pcm = reference.read_bytes()[44:]

    def controls(name: str, frame: int) -> dict[str, Any]:
        response = subprocess.check_output(
            [
                exe,
                "inspect",
                examples / f"{name}.sonus.json",
                "--controls",
                "--frame",
                str(frame),
                "--json",
            ]
        )
        return dict(json.loads(response)["controls"]["targets"])

    held = controls("seeded-modulation", 0)["notes.value"]["effective"]
    assert held == controls("seeded-modulation", 9599)["notes.value"]["effective"]
    assert held != controls("seeded-modulation", 9600)["notes.value"]["effective"]
    assert math.isclose(controls("tremolo", 12000)["volume1.gain"]["effective"], 0.875)
    assert math.isclose(
        controls("vibrato", 2400)["oscillator.frequency"]["effective"], 446
    )
    patch = json.loads(source.read_text())
    patch["routes"].reverse()
    patch["controls"].reverse()
    edited = root / "edited.json"
    output = root / "edited.wav"
    edited.write_text(json.dumps(patch))
    for size in (17, 128, 257):
        render(edited, output, "--block-size", str(size))
        assert output.read_bytes()[44:] == pcm
        output.unlink()
    render(
        edited, output, "--loop-start", "9550", "--loop-end", "9650", "--frames", "200"
    )
    assert output.read_bytes()[44:] == pcm[9550 * 4 : 9650 * 4] * 2
    output.unlink()
    patch["seed"] = "43"
    edited.write_text(json.dumps(patch))
    render(edited, output)
    assert output.read_bytes()[44:] != pcm
    output.unlink()

    macro = examples / "macro.sonus.json"
    before = macro.read_bytes()
    report = render(macro, output, "--macro", "intensity=0.25")
    assert (
        report["macro_overrides"] == {"intensity": 0.25}
        and macro.read_bytes() == before
    )
    output.unlink()
    render(macro, output, "--macro", "missing=1", code=3)
    render(macro, output, "--macro", "intensity=0", "--macro", "intensity=1", code=2)
    patch = json.loads(before)
    patch["routes"][0].update(minimum=24000, maximum=24500, policy="clamp")
    edited.write_text(json.dumps(patch))
    report = render(
        edited, output, "--frames", "203", "--loop-start", "11", "--loop-end", "111"
    )
    assert report["control_saturations"] == 203
    trace = json.loads(
        subprocess.check_output(
            [exe, "inspect", edited, "--controls", "--frame", "17", "--json"]
        )
    )["controls"]
    pitch = trace["targets"]["oscillator.frequency"]
    assert trace["frame"] == "17" and pitch["clamped"]
    assert pitch["effective"] == math.nextafter(24000, 0)
    assert pitch["contributions"][0]["route"] == "pitch"


with tempfile.TemporaryDirectory() as folder:
    verify_modulation(Path(folder))
    verify_automation(Path(folder))
    verify_transport(Path(folder))
    verify_timeline(Path(folder))
    verify_blocks(Path(folder))
    verify_levels(Path(folder))
    verify_failures(Path(folder))

with tempfile.TemporaryDirectory() as folder:
    wav_path = Path(folder) / "summary.wav"
    summary = subprocess.check_output(
        [exe, "render", gain, "--frames", "17", "--out", wav_path],
        text=True,
        timeout=10,
    )
    assert (
        "17 frames" in summary
        and "0 clipped samples" in summary
        and wav_path.name in summary
    )
    existing = subprocess.run(
        [exe, "render", gain, "--out", wav_path],
        check=False,
        capture_output=True,
        timeout=10,
    )
    assert existing.returncode == 4 and existing.stderr and not existing.stdout
