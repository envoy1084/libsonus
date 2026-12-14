"""Compare Google Benchmark runs on one machine with a caller-selected budget."""

import argparse
import json
import math
from pathlib import Path


def measurements(path: Path) -> tuple[tuple[str, ...], dict[str, float]]:
    document = json.loads(path.read_text())
    context = document["context"]
    identity = tuple(
        str(context[k]) for k in ("host_name", "num_cpus", "library_build_type")
    )
    results: dict[str, float] = {}
    for row in document["benchmarks"]:
        name = row["name"]
        if name in results or row.get("error_occurred"):
            raise ValueError(f"Expected one successful measurement of {name}")
        if name.startswith("render/"):
            if row["overruns"]:
                raise ValueError(f"{name} missed {row['overruns']} deadlines")
            value = row["p99_us"]
        else:
            value = (
                row["cpu_time"]
                * {"ns": 0.001, "us": 1, "ms": 1000, "s": 1000000}[row["time_unit"]]
            )
        if not math.isfinite(value) or value <= 0:
            raise ValueError(f"Invalid measurement for {name}")
        results[name] = value
    if not results:
        raise ValueError("Empty benchmark report")
    return identity, results


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--max-percent", type=float, required=True)
    args = parser.parse_args()
    if not math.isfinite(args.max_percent) or args.max_percent < 0:
        parser.error("Use a finite non-negative regression budget")
    old_host, old = measurements(args.baseline)
    new_host, new = measurements(args.candidate)
    if old_host != new_host or old.keys() != new.keys():
        parser.error("Use the same host, build type and set of cases")
    failed = False
    for name, value in old.items():
        delta = (new[name] / value - 1) * 100
        print(f"{name}: {value:.3f} to {new[name]:.3f} us ({delta:+.1f}%)")
        failed |= delta > args.max_percent
    if failed:
        raise SystemExit("Performance budget exceeded")


if __name__ == "__main__":
    main()
