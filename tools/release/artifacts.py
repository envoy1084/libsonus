"""Inventory the local development SDK and its vendored JSON implementation."""

import gzip
import hashlib
import json
import os
import tarfile
from pathlib import Path, PurePosixPath

VERSION = "0.0.1"
CLI = "bin/sonus.exe" if os.name == "nt" else "bin/sonus"
LIBRARY = "lib/sonus.lib" if os.name == "nt" else "lib/libsonus.a"
SCHEMA = "share/sonus/schemas/patch.schema.json"
PROJECT_LICENSE = "Apache-2.0"
PROJECT_NOTICES = {
    f"share/sonus/licenses/{name}": name for name in ("LICENSE", "NOTICE")
}
NOTICE = "share/sonus/licenses/nlohmann/LICENSE.MIT"
HEADER_HASH = "aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63"
NOTICE_HASH = "c0d068392ea65358b798b8c165103560f06e9e3b38c4ab4e2d8810a7b931af86"


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write_json(path: Path, value: object) -> None:
    path.write_text(
        json.dumps(value, indent=2, sort_keys=True) + "\n", encoding="utf-8"
    )


def normalize_sdk(archive: Path, output: Path, epoch: int) -> None:
    """Drop AppleDouble metadata and local owner names before inventory checks."""
    with (
        tarfile.open(archive, "r:gz") as source,
        output.open("xb") as raw,
        gzip.GzipFile(filename="", mode="wb", fileobj=raw, mtime=epoch) as stream,
        tarfile.open(fileobj=stream, mode="w|") as result,
    ):
        for member in sorted(source.getmembers(), key=lambda item: item.name):
            if member.isdir():
                continue
            if not member.isfile():
                raise ValueError(f"Non-file SDK entry {member.name}")
            body = source.extractfile(member)
            if body is None:
                raise ValueError(f"Missing payload {member.name}")
            if PurePosixPath(member.name).name.startswith("._") and body.read(
                8
            ) == bytes.fromhex("0005160700020000"):
                continue
            body.seek(0)
            clean = tarfile.TarInfo(member.name)
            clean.size = member.size
            clean.mode = 0o755 if member.name.endswith("/" + CLI) else 0o644
            clean.mtime = epoch
            result.addfile(clean, body)


def extract(archive: Path, destination: Path, expected: set[str]) -> Path:
    """Only extract locally produced archives with the expected regular files."""
    destination.mkdir()
    prefix = archive.name.removesuffix(".tar.gz")
    found: set[str] = set()
    with tarfile.open(archive, "r:gz") as package:
        for member in package:
            path = PurePosixPath(member.name)
            if (
                not path.parts
                or path.parts[0] != prefix
                or ".." in path.parts
                or "\\" in member.name
                or ":" in member.name
                or not (member.isfile() or member.isdir())
            ):
                raise ValueError(f"Invalid entry {member.name}")
            if member.isfile():
                key = path.relative_to(prefix).as_posix()
                if key in found or key not in expected:
                    raise ValueError(f"Unexpected entry {key}")
                found.add(key)
        if expected != found:
            raise ValueError(f"Missing entries {sorted(expected - found)}")
        package.extractall(destination, filter="data")
    return destination / prefix


def sdk_inventory(source: Path) -> set[str]:
    headers = {
        p.relative_to(source).as_posix()
        for p in (source / "include/sonus").rglob("*.hpp")
    }
    return headers | {
        CLI,
        LIBRARY,
        SCHEMA,
        NOTICE,
        *PROJECT_NOTICES,
        "lib/cmake/sonus/sonusConfig.cmake",
        "lib/cmake/sonus/sonusConfigVersion.cmake",
        "lib/cmake/sonus/sonusConfig-release.cmake",
    }


def payload(sdk: Path, source: Path) -> dict[str, str]:
    files = {name: digest(sdk / name) for name in sdk_inventory(source)}
    if files[NOTICE] != NOTICE_HASH or files[SCHEMA] != digest(
        source / "schemas/patch.schema.json"
    ):
        raise ValueError("Installed notice or schema changed")
    for installed, original in PROJECT_NOTICES.items():
        if files[installed] != digest(source / original):
            raise ValueError(f"Installed {original} differs from source")
    for name, sha in files.items():
        if name.startswith("include/") and sha != digest(source / name):
            raise ValueError(f"Installed header differs: {name}")
    return files


def sbom(source: Path, output: Path, commit: str) -> None:
    vendor = source / "third_party/nlohmann"
    if (
        digest(vendor / "json.hpp") != HEADER_HASH
        or digest(vendor / "LICENSE.MIT") != NOTICE_HASH
    ):
        raise ValueError("Review the vendored header and its license before packaging")
    write_json(
        output,
        {
            "bomFormat": "CycloneDX",
            "specVersion": "1.5",
            "version": 1,
            "metadata": {
                "component": {
                    "type": "library",
                    "name": "libsonus",
                    "version": VERSION,
                    "bom-ref": "libsonus",
                    "licenses": [{"license": {"id": PROJECT_LICENSE}}],
                    "copyright": (source / "NOTICE")
                    .read_text(encoding="utf-8")
                    .strip(),
                    "properties": [{"name": "sonus:git:commit", "value": commit}],
                }
            },
            "components": [
                {
                    "type": "library",
                    "name": "nlohmann/json",
                    "version": "3.12.0",
                    "bom-ref": "json",
                    "purl": "pkg:github/nlohmann/json@v3.12.0",
                    "licenses": [{"license": {"id": "MIT"}}],
                    "hashes": [{"alg": "SHA-256", "content": HEADER_HASH}],
                }
            ],
            "dependencies": [
                {"ref": "libsonus", "dependsOn": ["json"]},
                {"ref": "json", "dependsOn": []},
            ],
        },
    )
