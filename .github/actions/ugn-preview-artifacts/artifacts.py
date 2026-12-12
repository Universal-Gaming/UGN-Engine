#!/usr/bin/env python3
"""Carry verified, same-revision Windows binaries between preview matrix jobs."""

import argparse
import hashlib
import importlib.util
import json
import os
import re
import shutil
import sys
import urllib.error
import urllib.request
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[3]
TARGETS = {"editor", "template_debug", "template_release"}


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def packaging():
    spec = importlib.util.spec_from_file_location("ugn_packaging", ROOT / "dist/scripts/ugn_windows_preview.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def identity():
    commit, core = packaging().source_identity()
    flags = os.environ.get("UGN_SCONS_FLAGS", "").split()
    require(flags, "The workflow must supply the shared SCons flags")
    return {
        "schema": 1,
        "source_commit": commit,
        "preview_version": os.environ["UGN_PREVIEW_VERSION"],
        "inherited_engine_version": core,
        "platform": "windows-x86_64",
        "build_name": "ugn-preview",
        "scons_flags": flags,
        "workflow_run_id": os.environ.get("GITHUB_RUN_ID", ""),
    }


def remote_exists(resource):
    request = urllib.request.Request(
        f"https://api.github.com/repos/{os.environ['GITHUB_REPOSITORY']}/{resource}",
        headers={
            "Authorization": f"Bearer {os.environ['GH_TOKEN']}",
            "Accept": "application/vnd.github+json",
            "User-Agent": "UGN-preview-workflow",
        },
    )
    try:
        with urllib.request.urlopen(request, timeout=30):
            return True
    except urllib.error.HTTPError as error:
        if error.code == 404:
            return False
        raise RuntimeError(f"Release preflight failed with HTTP {error.code}") from None


def prepare():
    configured = (ROOT / "dist/ugn-preview-version.txt").read_text(encoding="utf-8").strip()
    version = os.environ.get("UGN_PREVIEW_OVERRIDE", "").strip() or configured
    require(re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+-preview\.[0-9]+", version), "Invalid UGN preview version")
    os.environ["UGN_PREVIEW_VERSION"] = version
    automatic = (
        os.environ.get("GITHUB_EVENT_NAME") == "push"
        and os.environ.get("GITHUB_REF") == "refs/heads/main"
        and os.environ.get("GITHUB_REPOSITORY") == "Universal-Gaming/UGN-Engine"
    )
    manual = (
        os.environ.get("GITHUB_EVENT_NAME") == "workflow_dispatch" and os.environ.get("UGN_PUBLISH_REQUESTED") == "true"
    )
    publish = automatic or manual
    tag = f"ugn-v{version}"
    exists = publish and (remote_exists(f"git/ref/tags/{tag}") or remote_exists(f"releases/tags/{tag}"))
    if exists:
        message = f"Skipped {tag}: its tag or release already exists. Change the preview version for a new release."
    else:
        packaging().source_identity()
        message = (
            f"Preparing {tag}; publication {'enabled after all checks' if publish else 'disabled (validation only)'}."
        )
    values = {
        "preview-version": version,
        "should-build": str(not exists).lower(),
        "publish": str(publish and not exists).lower(),
    }
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
        output.writelines(f"{key}={value}\n" for key, value in values.items())
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as summary:
            summary.write(f"## Windows preview\n\n{message}\n")
    print(message)


def stage(target, destination):
    require(target in TARGETS, "Unexpected build target")
    require(not destination.exists(), f"Artifact staging directory already exists: {destination}")
    module = packaging()
    manifest = identity()
    binaries = ROOT / "bin"
    gui = list(binaries.glob(f"*.windows.{target}.x86_64.exe"))
    console = list(binaries.glob(f"*.windows.{target}.x86_64.console.exe"))
    require(len(gui) == len(console) == 1, f"Expected one GUI/console pair for {target}")
    require(console[0].name.replace(".console.exe", ".exe") == gui[0].name, "Mismatched executable pair")
    files = set(gui + console)
    files.update(
        path
        for path in binaries.rglob("*")
        if path.is_file() and path.suffix.lower() == ".dll" and "build_deps" not in path.relative_to(binaries).parts
    )
    for name in ("D3D12Core.dll", "d3d12SDKLayers.dll"):
        require(binaries / name in files, f"Missing runtime sidecar: {name}")
    for path in sorted(files):
        module.check_x64_pe(path)
        output = destination / "bin" / path.relative_to(binaries)
        output.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, output)
    notices = module.copy_notices(module.dependency_directory(), destination / "sdk-licenses")
    require(notices > 0, "No SDK license notices were staged")
    manifest["target"] = target
    test_flags = "tests=yes" if target == "editor" else "tests=no"
    require(os.environ.get("UGN_TARGET_TEST_FLAGS") == test_flags, "Unexpected target test build flags")
    manifest["target_test_flags"] = test_flags
    manifest["files"] = [
        {"path": path.relative_to(destination).as_posix(), "size": path.stat().st_size, "sha256": digest(path)}
        for path in sorted(destination.rglob("*"))
        if path.is_file()
    ]
    (destination / "build-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Staged {target}: {len(files)} binaries and {notices} SDK notices from {manifest['source_commit']}")


def safe_path(value):
    require(isinstance(value, str) and "\\" not in value and ":" not in value, "Invalid artifact path")
    path = PurePosixPath(value)
    require(
        not path.is_absolute()
        and len(path.parts) >= 2
        and str(path) == value
        and not any(part in (".", "..") for part in path.parts)
        and path.parts[0] in ("bin", "sdk-licenses"),
        f"Unsafe artifact path: {value}",
    )
    return path


def merge(source):
    expected = identity()
    manifests = sorted(source.glob("*/build-manifest.json"))
    require(len(manifests) == len(TARGETS), "Expected exactly three target artifacts")
    targets = set()
    planned = {}
    for manifest_path in manifests:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        require(
            all(manifest.get(key) == value for key, value in expected.items()),
            f"Source/version/build settings differ in {manifest_path.parent.name}",
        )
        target = manifest.get("target")
        require(target in TARGETS and target not in targets, "Missing or duplicate build target")
        require(
            manifest.get("target_test_flags") == ("tests=yes" if target == "editor" else "tests=no"),
            "Editor must include the native test runner; game runtimes must exclude it",
        )
        targets.add(target)
        entries = manifest.get("files")
        require(isinstance(entries, list) and entries, "Empty build manifest")
        listed = set()
        for entry in entries:
            relative = safe_path(entry["path"])
            require(entry["path"] not in listed, "Duplicate path within artifact manifest")
            listed.add(entry["path"])
            path = manifest_path.parent.joinpath(*relative.parts)
            require(
                path.is_file()
                and not path.is_symlink()
                and path.resolve().is_relative_to(manifest_path.parent.resolve()),
                f"Missing/unsafe file: {relative}",
            )
            require(
                path.stat().st_size == entry["size"] and digest(path) == entry["sha256"],
                f"Artifact checksum mismatch: {relative}",
            )
            if relative.parts[0] == "bin":
                require(path.suffix.lower() in (".exe", ".dll"), f"Unexpected runtime payload: {relative}")
                output = ROOT / "bin" / Path(*relative.parts[1:])
            else:
                output = ROOT / "out/ugn-preview-sdk-licenses" / Path(*relative.parts[1:])
            if output in planned:
                require(planned[output][1] == entry["sha256"], f"Conflicting shared file across targets: {relative}")
            else:
                planned[output] = (path, entry["sha256"])
        actual = {
            path.relative_to(manifest_path.parent).as_posix()
            for path in manifest_path.parent.rglob("*")
            if path.is_file() and path != manifest_path
        }
        require(actual == listed, "Artifact contains unlisted or missing files")
        gui = [name for name in listed if name.startswith("bin/") and name.endswith(f".windows.{target}.x86_64.exe")]
        console = [
            name
            for name in listed
            if name.startswith("bin/") and name.endswith(f".windows.{target}.x86_64.console.exe")
        ]
        require(
            len(gui) == len(console) == 1 and console[0].replace(".console.exe", ".exe") == gui[0],
            f"Invalid executable pair in {target} artifact",
        )
        require(
            all(f"bin/{name}" in listed for name in ("D3D12Core.dll", "d3d12SDKLayers.dll")),
            "Missing D3D runtime sidecars",
        )
        require(any(name.startswith("sdk-licenses/") for name in listed), "Missing SDK notices")
    require(targets == TARGETS, "Not all build targets were verified")
    for output, (path, checksum) in planned.items():
        if output.exists():
            require(
                output.is_file() and digest(output) == checksum,
                f"Refusing to overwrite different existing file: {output}",
            )
        else:
            output.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, output)
    receipt = ROOT / "out/ugn-preview-inputs.json"
    receipt.write_text(
        json.dumps({**expected, "targets": sorted(targets), "verified_files": len(planned)}, indent=2) + "\n",
        encoding="utf-8",
    )
    print(f"Verified and merged all three targets: {len(planned)} unique files; conflicting DLLs are rejected")


def verify_release(directory):
    payloads = {path.name: path for path in directory.iterdir() if path.suffix.lower() in (".zip", ".tpz")}
    require(sum(name.endswith(".zip") for name in payloads) >= 2, "Expected editor and standalone-game ZIPs")
    require(sum(name.endswith(".tpz") for name in payloads) >= 1, "Expected matching export templates")
    checksums = {}
    for line in (directory / "SHA256SUMS.txt").read_text(encoding="utf-8").splitlines():
        match = re.fullmatch(r"([0-9a-fA-F]{64}) [ *]([A-Za-z0-9_.-]+)", line)
        require(match is not None, "Invalid checksum manifest line")
        checksum, name = match.groups()
        require(name not in checksums, "Duplicate checksum entry")
        checksums[name] = checksum.lower()
    require(set(checksums) == set(payloads), "Every release ZIP and TPZ must appear exactly once in SHA256SUMS.txt")
    for name, path in payloads.items():
        require(path.stat().st_size > 0 and digest(path) == checksums[name], f"Release checksum mismatch: {name}")
    require((directory / "release-notes.md").read_text(encoding="utf-8").strip(), "Release notes are empty")
    print(f"Verified all {len(payloads)} release payloads and their SHA-256 checksums")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("prepare")
    staging = commands.add_parser("stage")
    staging.add_argument("--target", required=True, choices=sorted(TARGETS))
    staging.add_argument("--output", type=Path, required=True)
    merging = commands.add_parser("merge")
    merging.add_argument("--input", type=Path, required=True)
    verifying = commands.add_parser("verify-release")
    verifying.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    try:
        if args.command == "prepare":
            prepare()
        elif args.command == "stage":
            stage(args.target, args.output)
        elif args.command == "merge":
            merge(args.input)
        else:
            verify_release(args.directory)
    except Exception as error:
        print(f"::error::{error}", file=sys.stderr)
        raise
