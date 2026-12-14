"""Merge per-process Clang profiles from the current native CTest run."""

import json
import os
import subprocess
import sys
from pathlib import Path


def verify_coverage(report: bytes) -> None:
    totals = json.loads(report)["data"][0]["totals"]
    for metric, minimum in (("lines", 93), ("branches", 82)):
        counts = totals[metric]
        if counts["count"] <= 0 or 100 * counts["covered"] < minimum * counts["count"]:
            raise ValueError(
                f"{metric} coverage below {minimum}%: {counts['covered']}/{counts['count']}"
            )


def coverage(build: Path, jobs: int) -> None:
    def llvm(name: str) -> list[str]:
        return ["xcrun", name] if sys.platform == "darwin" else [name]

    profiles = build / "profiles"
    profiles.mkdir(exist_ok=True)
    for old in profiles.glob("*.profraw"):
        old.unlink()
    tests = ["ctest", "--test-dir", str(build), "-LE", "package"]
    inventory = json.loads(subprocess.check_output([*tests, "--show-only=json-v1"]))
    executables = {
        entry["command"][0]
        for entry in inventory["tests"]
        if Path(entry["command"][0]).is_relative_to(build)
    }
    executables.add(str(build / ("sonus.exe" if os.name == "nt" else "sonus")))
    subprocess.run(
        [*tests, "--no-tests=error", "--output-on-failure", "-j", str(jobs)],
        env={**os.environ, "LLVM_PROFILE_FILE": str(profiles / "%p-%m.profraw")},
        check=True,
    )
    merged = str(build / "merged.profdata")
    subprocess.run(
        [*llvm("llvm-profdata"), "merge", "-sparse", str(profiles), "-o", merged],
        check=True,
    )
    objects = sorted(executables)
    args = [
        objects[0],
        *[arg for obj in objects[1:] for arg in ("-object", obj)],
        "-instr-profile",
        merged,
        "-ignore-filename-regex=(third_party|/tests/|/build/|/Applications/|/usr/)",
        "src",
        "include/sonus",
        "apps/sonus",
    ]
    subprocess.run([*llvm("llvm-cov"), "report", *args], check=True)
    subprocess.run(
        [
            *llvm("llvm-cov"),
            "show",
            "-format=html",
            "-output-dir",
            str(build / "html"),
            *args,
        ],
        check=True,
    )
    print(build / "html/index.html")
    summary = subprocess.run(
        [*llvm("llvm-cov"), "export", "-summary-only", *args],
        check=True,
        capture_output=True,
    )
    if summary.stderr:
        raise RuntimeError(summary.stderr.decode(errors="replace"))
    (build / "summary.json").write_bytes(summary.stdout)
    verify_coverage(summary.stdout)
