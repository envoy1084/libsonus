"""Rebuild a clean commit twice. Verify local archives without signing or uploading."""

import argparse
import json
import os
import platform
import shutil
import subprocess
import tempfile
import wave
from pathlib import Path

from artifacts import (
    CLI,
    PROJECT_LICENSE,
    VERSION,
    digest,
    extract,
    normalize_sdk,
    payload,
    sbom,
    sdk_inventory,
    write_json,
)

ROOT = Path(__file__).resolve().parents[2]
SOURCE_ROOTS = (
    "CMakeLists.txt",
    "CMakePresets.json",
    "README.md",
    "LICENSE",
    "NOTICE",
    ".clang-format",
    ".clang-tidy",
    ".clangd",
    ".editorconfig",
    "include",
    "src",
    "apps",
    "examples",
    "tests",
    "cmake",
    "tools",
    "third_party",
    "schemas",
    "docs",
    "benchmarks",
    ".github/workflows",
)


def capture(*args: str) -> str:
    return subprocess.check_output(args, text=True).strip()


def run(*args: str, cwd: Path) -> None:
    subprocess.run(args, cwd=cwd, check=True)


def source_archive(directory: Path, commit: str) -> tuple[Path, set[str]]:
    names = set(
        capture(
            "git", "ls-tree", "-r", "--name-only", commit, "--", *SOURCE_ROOTS
        ).splitlines()
    )
    name = f"libsonus-{VERSION}-source"
    archive = directory / f"{name}.tar.gz"
    run(
        "git",
        "archive",
        "--format=tar.gz",
        f"--prefix={name}/",
        f"--output={archive}",
        commit,
        "--",
        *SOURCE_ROOTS,
        cwd=ROOT,
    )
    return archive, names


def build(source: Path, work: Path, jobs: str) -> Path:
    run(
        "cmake",
        "-G",
        "Ninja",
        "-S",
        str(source),
        "-B",
        "build",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DSONUS_PACKAGE=ON",
        "-DBUILD_TESTING=OFF",
        "-DCMAKE_INSTALL_LIBDIR=lib",
        cwd=work,
    )
    binary = work / "build"
    run("cmake", "--build", ".", "--parallel", jobs, cwd=binary)
    run("cpack", "-G", "TGZ", "-C", "Release", cwd=binary)
    (archive,) = binary.glob("libsonus-*.tar.gz")
    if digest(archive) != Path(str(archive) + ".sha256").read_text().split()[0]:
        raise ValueError("CPack checksum mismatch")
    output = work / archive.name
    normalize_sdk(archive, output, int(os.environ["SOURCE_DATE_EPOCH"]))
    return output


def smoke(work: Path, sdk: Path, jobs: str) -> None:
    run(
        "cmake",
        "-G",
        "Ninja",
        "-S",
        "client",
        "-B",
        "consumer",
        "-DCMAKE_BUILD_TYPE=Release",
        f"-DCMAKE_PREFIX_PATH={sdk}",
        f"-DEXPECTED_VERSION={VERSION}",
        "-DEXPECTED_MAJOR=0",
        "-DEXPECTED_MINOR=0",
        cwd=work,
    )
    run("cmake", "--build", "consumer", "--parallel", jobs, cwd=work)
    run(
        "ctest",
        "--test-dir",
        "consumer",
        "--no-tests=error",
        "--output-on-failure",
        cwd=work,
    )
    executable = str(sdk / CLI)
    if capture(executable, "--version") != f"libsonus {VERSION}":
        raise ValueError("Unexpected installed CLI version")
    report = json.loads(
        capture(
            executable,
            "render",
            str(work / "fixture.json"),
            "--frames",
            "48000",
            "--block-size",
            "257",
            "--json",
            "--out",
            str(work / "probe.wav"),
        )
    )
    if (
        not report["success"]
        or report["audio"]["clipped_samples"]
        or report["schema_version"] != 0
    ):
        raise ValueError("Installed CLI smoke render failed")
    with wave.open(str(work / "probe.wav"), "rb") as wav:
        if (
            wav.getnframes(),
            wav.getnchannels(),
            wav.getframerate(),
            wav.getsampwidth(),
        ) != (48000, 2, 48000, 2) or not any(wav.readframes(48000)):
            raise ValueError("Unexpected smoke audio")


def rehearse(jobs: str) -> None:
    if capture("git", "status", "--porcelain"):
        raise SystemExit("A rehearsal requires a clean commit")
    commit = capture("git", "rev-parse", "HEAD")
    stamp = capture("git", "show", "-s", "--format=%ct", commit)
    os.environ.update(SOURCE_DATE_EPOCH=stamp, ZERO_AR_DATE="1")
    root = ROOT / "build/rehearsals"
    root.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix=commit[:12] + "-", dir=root))
    print(f"Local rehearsal {work}", flush=True)
    candidate = work / "candidate"
    candidate.mkdir()
    source_file, names = source_archive(candidate, commit)
    first = extract(source_file, work / "source-a", names)
    sbom(first, candidate / "sbom.cdx.json", commit)
    second = extract(source_file, work / "source-b", names)
    runs = []
    for ordinal, src in enumerate([first, second]):
        folder = src.parent
        artifact = build(src, folder, jobs)
        sdk = extract(artifact, folder / "relocated sdk", sdk_inventory(src))
        files = payload(sdk, src)
        shutil.copytree(src / "tests/consumer", folder / "client")
        shutil.copyfile(
            src / "examples/seeded-modulation.sonus.json", folder / "fixture.json"
        )
        # The consumer must not be able to fall back to either producer tree.
        src.rename(folder / "hidden-source")
        (folder / "build").rename(folder / "hidden-build")
        smoke(folder, sdk, jobs)
        if ordinal == 0:
            shutil.copyfile(artifact, candidate / artifact.name)
        runs.append((digest(artifact), files, digest(folder / "probe.wav")))
    differences = [name for name, sha in runs[0][1].items() if runs[1][1][name] != sha]
    write_json(
        candidate / "manifest.json",
        {
            "version": VERSION,
            "commit": commit,
            "source_date_epoch": stamp,
            "system": platform.system(),
            "machine": platform.machine(),
            "cmake": capture("cmake", "--version").splitlines()[0],
            "compiler": (work / "source-a/hidden-build/compiler.txt")
            .read_text()
            .strip(),
            "configuration": "Release",
            "generator": "Ninja",
            "source_sha256": digest(source_file),
            "sdk_hashes": [r[0] for r in runs],
            "files": runs[0][1],
            "different_files": differences,
            "render_hashes": [r[2] for r in runs],
            "signed": False,
            "project_license": PROJECT_LICENSE,
        },
    )
    if differences or runs[0][2] != runs[1][2]:
        raise ValueError(f"Rebuild differs. See {candidate / 'manifest.json'}")
    checksums = "".join(
        f"{digest(path)}  {path.name}\n" for path in sorted(candidate.iterdir())
    )
    (candidate / "SHA256SUMS").write_text(checksums, encoding="utf-8")
    print("Archive byte equality:", runs[0][0] == runs[1][0])
    print("Verified unsigned local candidate", candidate)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-j", "--jobs", type=int, default=4)
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("Job count must be positive")
    os.chdir(ROOT)
    rehearse(str(args.jobs))
