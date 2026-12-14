"""Run libsonus checks from any directory without importing a build system."""

import argparse
import os
import subprocess
import sys
from pathlib import Path

from ci.coverage_report import coverage

ROOT = Path(__file__).resolve().parents[1]


def run(*args: str) -> None:
    print("+", *args, flush=True)
    subprocess.run(args, check=True)


def build(preset: str, jobs: int) -> None:
    run(
        "cmake",
        "--preset",
        preset,
        "-DSONUS_REQUIRE_TESTS=ON",
        "-DBUILD_TESTING=ON",
        "-DSONUS_BUILD_CLI=ON",
        "-DSONUS_INSTALL=ON",
    )
    run("cmake", "--build", "--preset", preset, "--parallel", str(jobs))


def quality() -> None:
    files = [
        "CMakeLists.txt",
        *sorted(
            str(p)
            for folder in ("cmake", "apps", "tests", "benchmarks")
            for p in Path(folder).rglob("*")
            if p.name == "CMakeLists.txt" or p.suffix == ".cmake"
        ),
    ]
    run("cmake-format", "--check", *files)
    run("cmake-lint", *files)
    run("ruff", "check", "--no-cache", "tools", "tests")
    run("ruff", "format", "--check", "--no-cache", "tools", "tests")
    run("mypy", "--strict", "--cache-dir", "build/mypy", "tools", "tests")
    run("cmake", "--build", "--preset", "debug", "--target", "format-check", "lint")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "mode", choices=("quick", "full", "quality", "coverage", "docs", "package")
    )
    parser.add_argument("-j", "--jobs", type=int, default=4)
    parser.add_argument("-R", "--regex", help="Select tests in quick mode")
    args = parser.parse_args()
    if args.jobs < 1 or (args.regex and args.mode != "quick"):
        parser.error("Use a positive job count and limit -R to quick mode")
    os.chdir(ROOT)
    if args.mode == "package":
        run(sys.executable, "tools/release/rehearse.py", "-j", str(args.jobs))
        return
    if args.mode == "coverage":
        build("coverage", args.jobs)
        coverage(ROOT / "build/coverage", args.jobs)
        return
    if args.mode == "docs":
        run("cmake", "--preset", "debug")
        run("cmake", "--build", "--preset", "debug", "--target", "api-docs")
        return
    for preset in (
        ["debug", "release", "sanitize"] if args.mode == "full" else ["debug"]
    ):
        build(preset, args.jobs)
        if args.mode == "quality":
            break
        selection = (
            ["-R", args.regex]
            if args.regex
            else ["-LE", "package"]
            if args.mode == "quick"
            else []
        )
        run(
            "ctest",
            "--preset",
            preset,
            "--no-tests=error",
            "--output-on-failure",
            "-j",
            str(args.jobs),
            "--output-junit",
            str(ROOT / "build" / preset / "results.xml"),
            *selection,
        )
    if args.mode == "quick":
        run("cmake", "--build", "--preset", "debug", "--target", "format-check")
    else:
        quality()


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        raise SystemExit(error.returncode) from error
