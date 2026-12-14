"""Inspect mono or stereo PCM16 without loading the entire recording."""

import argparse
import json
import math
import os
import struct
from dataclasses import dataclass
from typing import Any, BinaryIO


def layout(source: BinaryIO) -> tuple[int, int, int]:
    magic, size, form = struct.unpack("<4sI4s", source.read(12))
    end = size + 8
    if magic != b"RIFF" or form != b"WAVE" or end != os.fstat(source.fileno()).st_size:
        raise ValueError("invalid RIFF/WAVE length or signature")
    fmt = None
    offset = None
    frames = 0
    while source.tell() < end:
        tag, length = struct.unpack("<4sI", source.read(8))
        following = source.tell() + length + length % 2
        if following > end:
            raise ValueError("truncated chunk")
        if tag == b"fmt ":
            if fmt or length < 16:
                raise ValueError("invalid format chunk")
            codec, count, rate, speed, stride, bits = struct.unpack(
                "<HHIIHH", source.read(16)
            )
            if (
                codec != 1
                or count not in (1, 2)
                or bits != 16
                or not rate
                or stride != count * 2
                or speed != stride * rate
            ):
                raise ValueError("expected mono or stereo PCM16")
            fmt = (count, rate)
        elif tag == b"data":
            if not fmt or offset or length % (2 * fmt[0]):
                raise ValueError("misplaced, repeated or partial audio data")
            offset = source.tell()
            frames = length // (2 * fmt[0])
        source.seek(following)
    if not fmt or not offset:
        raise ValueError("missing format or data")
    source.seek(offset)
    return fmt[0], fmt[1], frames


def db(value: float) -> float | None:
    return 20 * math.log10(value) if value else None


@dataclass
class Channel:
    low: int = 32767
    high: int = -32768
    total: int = 0
    squares: int = 0
    silent: int = 0
    first: int | None = None
    last: int | None = None
    rails: int = 0
    run: int = 0
    longest: int = 0
    previous: int = 0
    crossings: int = 0
    sine: float = 0
    cosine: float = 0

    def add(self, index: int, code: int, sine: float, cosine: float) -> None:
        self.low = min(self.low, code)
        self.high = max(self.high, code)
        self.total += code
        self.squares += code * code
        self.sine += code * sine
        self.cosine += code * cosine
        if code:
            if self.first is None:
                self.first = index
            self.last = index
            self.crossings += self.previous * code < 0
            self.previous = code
        else:
            self.silent += 1
        if code in (-32768, 32767):
            self.rails += 1
            self.run += 1
            self.longest = max(self.longest, self.run)
        else:
            self.run = 0

    def levels(self, n: int, target: bool) -> dict[str, float | None]:
        peak = max(abs(self.low), abs(self.high)) / 32768 if n else 0
        rms = math.sqrt(self.squares / n) / 32768 if n else 0
        return {
            "minimum": self.low / 32768 if n else None,
            "maximum": self.high / 32768 if n else None,
            "peak": peak if n else None,
            "peak_dbfs": db(peak),
            "peak_to_peak": (self.high - self.low) / 32768 if n else None,
            "rms": rms if n else None,
            "rms_dbfs": db(rms),
            "dc": self.total / n / 32768 if n else None,
            "crest_factor": peak / rms if rms else None,
            "silent_frames": self.silent,
            "first_nonzero": self.first,
            "last_nonzero": self.last,
            "rail_samples": self.rails,
            "longest_rail_run": self.longest,
            "zero_crossings": self.crossings,
            "tone_amplitude": 2 * math.hypot(self.sine, self.cosine) / n / 32768
            if n and target
            else None,
        }


def analyze(source: BinaryIO, tone: float | None) -> dict[str, Any]:
    count, rate, n = layout(source)
    if tone is not None and not 0 < tone < rate / 2:
        raise ValueError("tone must lie between zero and Nyquist")
    step = math.tau * (tone or 0) / rate
    channels = [Channel() for _ in range(count)]
    cross = 0
    for start in range(0, n, 4096):
        size = min(4096, n - start) * count * 2
        block = source.read(size)
        if len(block) != size:
            raise ValueError("truncated samples")
        for i, frame in enumerate(struct.iter_unpack("<" + "h" * count, block), start):
            sine, cosine = (
                (math.sin(step * i), math.cos(step * i)) if tone else (0.0, 0.0)
            )
            for channel, code in zip(channels, frame, strict=True):
                channel.add(i, code, sine, cosine)
            if count == 2:
                cross += frame[0] * frame[1]
    correlation = None
    if count == 2:
        left, right = channels
        variance = (n * left.squares - left.total**2) * (
            n * right.squares - right.total**2
        )
        if variance:
            correlation = (n * cross - left.total * right.total) / math.sqrt(variance)
    return {
        "rate_hz": rate,
        "channels": count,
        "frames": n,
        "duration_seconds": n / rate,
        "tone_hz": tone,
        "correlation": correlation,
        "levels": [c.levels(n, tone is not None) for c in channels],
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--tone", type=float)
    parser.add_argument("--build")
    parser.add_argument("--gain", type=float)
    parser.add_argument("--block-size", type=int)
    parser.add_argument("--seed", type=int)
    args = parser.parse_args()
    if args.gain is not None and not math.isfinite(args.gain):
        parser.error("gain must be finite")
    if args.block_size is not None and args.block_size < 1:
        parser.error("block size must be positive")
    try:
        with open(args.file, "rb") as source:
            report = analyze(source, args.tone)
    except (ValueError, OSError, struct.error) as error:
        parser.error(str(error))
    report.update(
        build=args.build, gain=args.gain, block_size=args.block_size, seed=args.seed
    )
    if args.json:
        print(json.dumps(report, allow_nan=False))
        return
    levels = report.pop("levels")
    for key, value in report.items():
        print(key, value if value is not None else "n/a")
    for index, row in enumerate(levels, 1):
        print(f"Channel {index}")
        for key, value in row.items():
            print(" ", key, value if value is not None else "n/a")
        if row["rail_samples"]:
            print("  Possible clipping")


if __name__ == "__main__":
    main()
