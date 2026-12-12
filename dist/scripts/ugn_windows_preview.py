#!/usr/bin/env python3
"""Package the Windows editor and validate the exact renamed files we ship."""

import argparse
import hashlib
import importlib.util
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import zipfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "out" / "ugn-preview"
LOGS = OUTPUT / "logs"
PREVIEW_VERSION = os.environ.get("UGN_PREVIEW_VERSION", "0.1.0-preview.1")
LEGAL_NAME = re.compile(r"license|licence|copying|copyright|notice|authors|credits|(^|[._-])ofl", re.I)
ANSI = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def source_identity():
    require(re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+-preview\.[0-9]+", PREVIEW_VERSION), "Invalid UGN preview version")
    checkout = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    commit = os.environ.get("GITHUB_SHA") or checkout
    require(re.fullmatch(r"[0-9a-fA-F]{40}", commit), "Expected the exact 40-character source commit")
    require(checkout.lower() == commit.lower(), "Checked-out source differs from the requested workflow revision")
    spec = importlib.util.spec_from_file_location("engine_version", ROOT / "version.py")
    version = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(version)
    require(version.name == "UGN Engine", "Preview must be built from the UGN-branded source revision")
    return commit.lower(), f"{version.major}.{version.minor}.{version.patch}-{version.status}"


def dependency_directory():
    # Match get_opts() and the SDK installers, including their MSYS behavior.
    if os.environ.get("LOCALAPPDATA") and not os.environ.get("MSYSTEM"):
        return Path(os.environ["LOCALAPPDATA"]) / "Orblit" / "build_deps"
    return ROOT / "bin" / "build_deps"


def check_dependencies():
    deps = dependency_directory()
    required_files = [
        "agility_sdk/build/native/bin/x64/D3D12Core.dll",
        "agility_sdk/build/native/bin/x64/d3d12SDKLayers.dll",
        "mesa-x86_64-msvc/bin/libNIR.windows.x86_64.lib",
        "accesskit/include/accesskit.h",
        "accesskit/lib/windows/x86_64/msvc/static/accesskit.lib",
        "accesskit/version",
    ]
    required_files += [f"angle-x86_64-msvc/{name}.windows.x86_64.lib" for name in ("libANGLE", "libEGL", "libGLES")]
    for relative in required_files:
        path = deps / relative
        require(path.is_file() and path.stat().st_size > 0, f"Required build dependency is missing or empty: {path}")
    require((deps / "accesskit/version").read_text().strip() == "0.23.1", "AccessKit must match the engine's required 0.23.1 SDK")
    print(f"Verified required x64 SDK files in {deps}")


def check_x64_pe(path):
    """Reject empty, non-Windows, or wrong-architecture package binaries."""
    with path.open("rb") as binary:
        header = binary.read(64)
        require(len(header) == 64 and header[:2] == b"MZ", f"Not a Windows PE binary: {path.name}")
        binary.seek(struct.unpack_from("<I", header, 60)[0])
        pe = binary.read(6)
    require(pe == b"PE\0\0\x64\x86", f"Not a Windows x86_64 PE binary: {path.name}")


def copy_notices(source, destination):
    count = 0
    if source.is_dir():
        for path in sorted(source.rglob("*")):
            if path.is_file() and (LEGAL_NAME.search(path.name) or "licenses" in [p.lower() for p in path.parts]):
                target = destination / path.relative_to(source)
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, target)
                count += 1
    return count


def smoke(binary, name, args, timeout=120):
    """Run one real process with a deadline and retain output on every outcome."""
    started = time.monotonic()
    command = [str(binary), *args]
    log = LOGS / f"{name}.txt"
    try:
        process = subprocess.Popen(
            command, cwd=binary.parent, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, encoding="utf-8", errors="replace",
        )
    except OSError as error:
        log.write_text(f"Could not launch packaged editor: {error}\n", encoding="utf-8")
        raise
    try:
        output, _ = process.communicate(timeout=timeout)
    except subprocess.TimeoutExpired as expired:
        # The console wrapper owns its GUI child in a Windows kill-on-close job.
        # Kill the tree first; still retain partial logs if taskkill itself fails.
        try:
            subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"], check=False, timeout=15)
        except (OSError, subprocess.TimeoutExpired):
            process.kill()
        try:
            output, _ = process.communicate(timeout=15)
        except subprocess.TimeoutExpired:
            process.kill()
            output = expired.output or ""
            if isinstance(output, bytes):
                output = output.decode("utf-8", errors="replace")
        log.write_text(ANSI.sub("", output), encoding="utf-8")
        raise RuntimeError(f"{name} exceeded its {timeout}-second deadline")
    clean_output = ANSI.sub("", output)
    log.write_text(clean_output, encoding="utf-8")
    print(f"{name}: exit {process.returncode}, {time.monotonic() - started:.2f}s")
    print(clean_output)
    require(process.returncode == 0, f"{name} exited with {process.returncode}")
    require("ERROR:" not in clean_output, f"{name} reported an engine error")
    # Retain the upstream crash/leak/assertion checks as well as process status.
    subprocess.run([sys.executable, str(ROOT / "dist/scripts/check_ci_log.py"), str(log)], check=True)
    return {"name": name, "arguments": args, "exit_code": 0, "duration_seconds": round(time.monotonic() - started, 2)}, clean_output


def main():
    require(sys.platform == "win32", "This packaging and executable-check script must run on Windows.")
    commit, core_version = source_identity()

    consoles = sorted((ROOT / "bin").glob("*.windows.editor.x86_64.console.exe"))
    require(len(consoles) == 1, f"Expected one x64 editor console wrapper, found {len(consoles)}")
    console_source = consoles[0]
    gui_source = console_source.with_name(console_source.name.replace(".console.exe", ".exe"))
    require(gui_source.is_file(), "Matching GUI editor executable was not built")

    OUTPUT.mkdir(parents=True, exist_ok=True)
    LOGS.mkdir(parents=True, exist_ok=True)
    package_name = f"UGN-Engine-{PREVIEW_VERSION}-windows-x86_64"
    package = OUTPUT / package_name
    require(not package.exists(), "Output package already exists; use a clean build workspace")
    package.mkdir()
    for path in sorted((ROOT / "bin").rglob("*")):
        relative = path.relative_to(ROOT / "bin")
        if not path.is_file() or "build_deps" in relative.parts:
            continue
        # Never bundle a stale template, another architecture, build object,
        # archive, or local project from bin/. Only this editor pair and DLLs.
        if path not in (gui_source, console_source) and path.suffix.lower() != ".dll":
            continue
        check_x64_pe(path)
        if path == gui_source:
            relative = Path("UGN-Engine.exe")
        elif path == console_source:
            relative = Path("UGN-Engine.console.exe")
        target = package / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, target)
    require((package / "D3D12Core.dll").is_file(), "D3D12 runtime sidecar is missing")
    require((package / "d3d12SDKLayers.dll").is_file(), "D3D12 SDK layers sidecar is missing")
    shutil.copy2(ROOT / "LICENSE.md", package / "LICENSE.md")
    notices = copy_notices(ROOT / "external_libs", package / "licenses" / "external_libs")
    require(notices > 0, "No third-party license notices were collected")
    # SDK installers use LOCALAPPDATA on Windows, or bin/build_deps under MSYS.
    dependency_paths = [(ROOT / "bin/build_deps", "bin-build-deps")]
    if os.environ.get("LOCALAPPDATA"):
        dependency_paths.append((Path(os.environ["LOCALAPPDATA"]) / "Orblit/build_deps", "windows-build-deps"))
    for source, name in dependency_paths:
        notices += copy_notices(source, package / "licenses" / name)

    # Keep this preview's settings local, including during CI smoke checks.
    # The engine recognizes an empty _sc_ file beside the executable.
    (package / "_sc_").touch()
    runner = package / "UGN-Engine.console.exe"
    project = OUTPUT / "smoke-project"
    require(not project.exists(), "Smoke fixture already exists; use a clean build workspace")
    shutil.copytree(ROOT / "tests/project", project, ignore=shutil.ignore_patterns(".orblit", ".godot"))
    results = []
    result, version_text = smoke(runner, "version", ["--version"], 30)
    results.append(result)
    require("ugn-preview" in version_text, "Binary does not identify itself as a UGN preview build")
    require(f".{commit[:9]}" in version_text, "Compiled editor does not identify the expected source commit")
    result, help_text = smoke(runner, "help", ["--help"], 30)
    results.append(result)
    require("UGN Engine" in help_text, "Compiled application help does not show UGN Engine branding")
    for name, args in [
        ("import", ["--headless", "--import", "--path", str(project)]),
        ("editor", ["--headless", "--editor", "--path", str(project), "--quit-after", "10"]),
        ("project", ["--headless", "--path", str(project), "--quit-after", "10"]),
    ]:
        result, _ = smoke(runner, name, args)
        # The fixture lives outside the ZIP; identify it without embedding the
        # runner's absolute workspace path in the distributed manifest.
        result["arguments"] = ["<smoke-project>" if arg == str(project) else arg for arg in args]
        results.append(result)

    # Never distribute CI settings, caches or recent-project paths. The marker
    # remains so the user's first launch creates a clean local editor_data.
    editor_data = package / "editor_data"
    if editor_data.exists():
        shutil.rmtree(editor_data)

    manifest = {
        "product": "UGN Engine", "preview_version": PREVIEW_VERSION,
        "inherited_engine_version": core_version, "source_commit": commit,
        "platform": "windows-x86_64", "gui_executable": "UGN-Engine.exe",
        "console_executable": "UGN-Engine.console.exe", "code_signed": False,
        "self_contained_settings": True,
        "export_templates_included": False, "license_notice_files": notices,
        "interactive_gui_tested": False, "game_export_tested": False,
        "executable_version_output": version_text.strip(), "smoke_checks": results,
        "validation_scope": "Headless startup, import and scene execution; interactive graphics and hardware behavior require user testing.",
    }
    (package / "BUILD-INFO.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    readme = f"""UGN Engine {PREVIEW_VERSION} — Windows x64 preview

Extract the entire ZIP to a writable folder, then launch UGN-Engine.exe.
Keep the included DLLs and other files beside the editor. For diagnostic console
output, launch UGN-Engine.console.exe.
Keep the included _sc_ marker: it stores this preview's settings and cache in
editor_data beside the editor. That folder is created cleanly on your first launch.

This is a first UGN-branded editor preview built from the Orblit foundation.
UGN preview version: {PREVIEW_VERSION}
Inherited engine version: {core_version}
Source commit: {commit}

The renamed binaries passed --version, --help, headless project import,
headless editor startup and headless sample-scene execution in Windows CI.
Interactive graphics, GPU behavior and the visual theme need real hardware testing.
This portable preview is unsigned and is not a production-ready release.

This package contains the editor only. Matching UGN export templates are not
included, so creating standalone game executables is not validated by this preview.
Do not assume upstream export templates match a modified UGN engine build.

Source and release notes: https://github.com/Universal-Gaming/UGN-Engine
Website: https://universal-gaming.github.io/UGN-Engine/
Upstream engine: https://github.com/ChxisB/orblit

Original copyright and license notices are retained in LICENSE.md and licenses/.
The UGN identity does not replace the authorship of upstream engine components.
"""
    (package / "START-HERE.txt").write_text(readme, encoding="utf-8")
    archive = Path(shutil.make_archive(str(OUTPUT / package_name), "zip", root_dir=OUTPUT, base_dir=package_name))
    with zipfile.ZipFile(archive) as zipped:
        require(zipped.testzip() is None, "Generated ZIP failed its CRC integrity check")
    with archive.open("rb") as archive_file:
        digest = hashlib.file_digest(archive_file, "sha256").hexdigest()
    (OUTPUT / "SHA256SUMS.txt").write_text(f"{digest}  {archive.name}\n", encoding="utf-8")
    (OUTPUT / "release-notes.md").write_text(
        f"# UGN Engine {PREVIEW_VERSION}\n\n"
        "A portable **Windows x64 editor preview** built from the UGN-branded source. "
        "Extract the entire ZIP to a writable folder and open **UGN-Engine.exe**. "
        "Keep the `_sc_` marker to store settings locally in `editor_data`; no CI settings are shipped.\n\n"
        f"- Source revision: `{commit}`\n- Inherited engine core: `{core_version}`\n"
        "- Checked on Windows: version/help, headless import, editor startup, and sample-scene execution.\n"
        "- Original engine license and third-party notices included.\n"
        "- SHA-256 checksum supplied for the ZIP.\n\n"
        "**Testing scope:** This is unsigned preview software for editor testing. "
        "Interactive rendering and the visual theme still need testing on real hardware. "
        "Matching UGN export templates are not included; standalone game export is not part of this preview.\n",
        encoding="utf-8",
    )
    print(json.dumps(manifest, indent=2))
    print(f"Created {archive.name} ({archive.stat().st_size:,} bytes), SHA-256 {digest}")
    if os.environ.get("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
            output.write(f"preview-version={PREVIEW_VERSION}\npackage-name={package_name}\n")
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as summary:
            summary.write(f"## UGN Engine {PREVIEW_VERSION}\n\nSource: `{commit}`\n\n")
            summary.write("All five smoke checks passed on the packaged, renamed Windows editor.\n\n")
            summary.write(f"Package: `{archive.name}`\n\nSHA-256: `{digest}`\n\n")
            summary.write("Editor-only preview; no UGN export templates. Interactive graphics require hardware testing.\n")


if __name__ == "__main__":
    try:
        parser = argparse.ArgumentParser(description=__doc__)
        parser.add_argument("--check-source", action="store_true", help="Validate version and source identity without compiling")
        parser.add_argument("--check-dependencies", action="store_true", help="Check required downloaded x64 SDK files")
        arguments = parser.parse_args()
        if arguments.check_source or arguments.check_dependencies:
            commit, core = source_identity()
            print(f"UGN preview {PREVIEW_VERSION}: source {commit}, inherited core {core}")
            if arguments.check_dependencies:
                check_dependencies()
        else:
            main()
    except Exception as error:
        print(f"::error::{error}", file=sys.stderr)
        raise
