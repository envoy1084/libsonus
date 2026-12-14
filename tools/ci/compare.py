"""Compare Google Benchmark runs on one machine with a caller-selected budget."""

import argparse
import json
import math
from pathlib import Path
from statistics import median

Case = tuple[str, int, int, int, int]


def measurements(
    path: Path, percentile: str, misses: list[str]
) -> tuple[tuple[str, ...], dict[Case, float]]:
    document = json.loads(path.read_text())
    context = document["context"]
    identity = tuple(
        str(context[k])
        for k in (
            "host_name",
            "num_cpus",
            "library_build_type",
            "build",
            "compiler",
            "platform",
        )
    )
    samples: dict[Case, dict[int, float]] = {}
    for row in document["benchmarks"]:
        if row["run_type"] == "aggregate":
            continue
        name = row["name"]
        count = row["repetitions"]
        index = row["repetition_index"]
        case = (
            name,
            count,
            0 if name.startswith("primitive/") else row["iterations"],
            row.get("rate_hz", 0),
            row.get("channels", 0),
        )
        group = samples.setdefault(case, {})
        if (
            index in group
            or not 0 <= index < count
            or row.get("error_occurred")
            or row.get("skipped")
        ):
            raise ValueError(f"Invalid repetition {index} for {name}")
        if name.startswith("render/"):
            if row["allocations"] or row["releases"]:
                raise ValueError(f"{name} performed heap work")
            if row["overruns"]:
                misses.append(f"{path.name} {name} missed {row['overruns']} deadlines")
            value = row[percentile]
        else:
            value = (
                row["cpu_time"]
                * {"ns": 0.001, "us": 1, "ms": 1000, "s": 1000000}[row["time_unit"]]
            )
        if not math.isfinite(value) or value <= 0:
            raise ValueError(f"Invalid measurement for {name}")
        group[index] = value
    results: dict[Case, float] = {}
    for case, values in samples.items():
        if len(values) != case[1]:
            raise ValueError(f"Incomplete repetitions for {case[0]}")
        results[case] = median(values.values())
    if not results:
        raise ValueError("Empty benchmark report")
    return identity, results


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--max-percent", type=float, required=True)
    parser.add_argument(
        "--percentile", choices=("p50", "p95", "p99", "p999"), default="p99"
    )
    args = parser.parse_args()
    if not math.isfinite(args.max_percent) or args.max_percent < 0:
        parser.error("Use a finite non-negative regression budget")
    misses: list[str] = []
    old_host, old = measurements(args.baseline, args.percentile + "_us", misses)
    new_host, new = measurements(args.candidate, args.percentile + "_us", misses)
    if old_host != new_host or old.keys() != new.keys():
        parser.error("Match host, platform, compiler, build, cases and repetitions")
    for message in misses:
        print(message)
    failed = bool(misses)
    for name, value in old.items():
        delta = (new[name] / value - 1) * 100
        print(f"{name[0]}: {value:.3f} to {new[name]:.3f} us ({delta:+.1f}%)")
        failed |= delta > args.max_percent
    if failed:
        print("Performance budget exceeded")
        raise SystemExit(3)


if __name__ == "__main__":
    main()
