"""Alternate two compatible Sonus benchmark binaries on the same machine."""

import argparse
import json
import subprocess
import sys
from pathlib import Path
from typing import Any


def collect(binaries: list[Path], output: Path, rounds: int) -> None:
    reports: list[dict[str, Any]] = [{}, {}]
    for index in range(rounds):
        for side in range(2) if index % 2 == 0 else range(1, -1, -1):
            label = ("baseline", "candidate")[side]
            path = output / f"{label}-{index}.json"
            subprocess.run(
                [
                    binaries[side],
                    f"--benchmark_out={path}",
                    "--benchmark_out_format=json",
                ],
                check=True,
                stdout=subprocess.DEVNULL,
            )
            run = json.loads(path.read_text())
            report = reports[side]
            if not report:
                report.update(context=run["context"], benchmarks=[])
            for row in run["benchmarks"]:
                if row["run_type"] != "iteration" or row["repetitions"] != 1:
                    raise ValueError("Expected a single run per case")
                row.update(repetition_index=index, repetitions=rounds)
                report["benchmarks"].append(row)
    for name, report in zip(("baseline", "candidate"), reports, strict=True):
        (output / f"{name}.json").write_text(json.dumps(report, indent=2))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rounds", type=int, default=7)
    parser.add_argument("--max-percent", type=float, required=True)
    parser.add_argument("--advisory", action="store_true")
    args = parser.parse_args()
    if args.rounds < 3:
        parser.error("Use at least three rounds")
    output: Path = args.output
    output.mkdir(parents=True, exist_ok=False)
    collect([args.baseline.resolve(), args.candidate.resolve()], output, args.rounds)
    failed = False
    for percentile in ("p50", "p99"):
        command = [
            sys.executable,
            str(Path(__file__).with_name("compare.py")),
            str(output / "baseline.json"),
            str(output / "candidate.json"),
            "--max-percent",
            str(args.max_percent),
            "--percentile",
            percentile,
        ]
        result = subprocess.run(command, check=False, capture_output=True, text=True)
        report = result.stdout + result.stderr
        (output / f"{percentile}.txt").write_text(report)
        print(percentile, report, sep="\n")
        if result.returncode == 3 and args.advisory:
            print(f"::warning::Review {percentile} timing budget and deadline misses")
        else:
            failed |= result.returncode != 0
    if failed:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
