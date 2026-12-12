#!/usr/bin/env python3
"""Build evidence for matching UGN Windows templates and real standalone exports."""

import argparse
import hashlib
import json
import os
import re
import shutil
import sys
import tempfile
import zipfile
from pathlib import Path

import ugn_windows_preview as preview


ROOT = preview.ROOT
OUTPUT = ROOT / "out/ugn-exports"
LOGS = OUTPUT / "logs"
INPUTS = ROOT / "out/ugn-export-inputs"
TARGETS = ("template_debug", "template_release")
require = preview.require


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def template_version(version_output, commit):
    """Use the compiled configuration, including patch/module/precision suffixes."""
    match = re.fullmatch(r"([0-9]+\.[0-9]+(?:\.[A-Za-z0-9_-]+)+)\.ugn-preview\.([0-9a-f]{9})", version_output.strip())
    require(match is not None, "Unexpected compiled UGN version string")
    require(match[2] == commit[:9], "Compiled binary does not match this workflow's source revision")
    return match[1]


def check_runtime_markers(output, dimension):
    ready = f"UGN_EXPORT_SMOKE_{dimension.upper()}_READY"
    ticked = f"UGN_EXPORT_SMOKE_{dimension.upper()}_TICKED"
    lines = output.splitlines()
    require(lines.count(ready) == 1, f"{dimension}: scene start graph did not run exactly once")
    require(lines.count(ticked) == 1, f"{dimension}: delayed graph continuation did not run exactly once")
    require(lines.index(ready) < lines.index(ticked), f"{dimension}: runtime markers are out of order")


def checked(binary, name, args, timeout=180):
    preview.LOGS = LOGS
    LOGS.mkdir(parents=True, exist_ok=True)
    result, output = preview.smoke(binary, name, args, timeout)
    result["arguments"] = [arg.replace(str(ROOT), "<source>") for arg in result["arguments"]]
    return result, output


def verify_component(directory, commit, target):
    receipt = json.loads((directory / "component-info.json").read_text(encoding="utf-8"))
    require(receipt["source_commit"] == commit, "Template artifact comes from another source revision")
    require(receipt["target"] == target, "Template artifact has the wrong build target")
    template_version(receipt["version_output"], commit)
    expected = set(receipt["files"])
    actual = {str(p.relative_to(directory)).replace("\\", "/") for p in directory.rglob("*") if p.is_file()}
    require(actual == expected | {"component-info.json"}, "Template artifact file list differs from its manifest")
    for name, expected_hash in receipt["files"].items():
        path = directory / name
        require(path.resolve().is_relative_to(directory.resolve()), "Template artifact contains an escaping path")
        require(digest(path) == expected_hash, f"Template artifact checksum mismatch: {name}")
    return receipt


def stage_template(target):
    commit, _ = preview.source_identity()
    kind = target.removeprefix("template_")
    directory = ROOT / "out/ugn-export-components" / target
    require(not directory.exists(), "Template output already exists; use a clean build workspace")
    directory.mkdir(parents=True)
    consoles = list((ROOT / "bin").glob(f"*.windows.{target}.x86_64.console.exe"))
    require(len(consoles) == 1, "Expected exactly one console wrapper for the requested target")
    console = consoles[0]
    gui = console.with_name(console.name.replace(".console.exe", ".exe"))
    require(gui.is_file(), "The template's matching GUI executable is missing")
    for source, filename in (
        (gui, f"windows_{kind}_x86_64.exe"),
        (console, f"windows_{kind}_x86_64.console.exe"),
    ):
        preview.check_x64_pe(source)
        shutil.copy2(source, directory / filename)
    # Match the names the Windows exporter searches for, as upstream release.yml does.
    for source in sorted((ROOT / "bin").glob("*.dll")):
        preview.check_x64_pe(source)
        filename = source.name if ".x86_64." in source.name else f"{source.stem}.x86_64.dll"
        shutil.copy2(source, directory / filename)
    for filename in ("D3D12Core.x86_64.dll", "d3d12SDKLayers.x86_64.dll"):
        require((directory / filename).is_file(), f"Missing required template runtime: {filename}")
    result, version_output = checked(directory / f"windows_{kind}_x86_64.console.exe", f"{target}-version", ["--version"], 30)
    configuration = template_version(version_output, commit)
    receipt = {
        "source_commit": commit, "target": target, "architecture": "x86_64",
        "template_configuration": configuration, "version_output": version_output.strip(),
        "checks": [result],
        "files": {p.name: digest(p) for p in sorted(directory.iterdir()) if p.is_file()},
    }
    (directory / "component-info.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(receipt, indent=2))


def extract_editor(commit):
    directory = INPUTS / "editor"
    archives = list(directory.glob("*.zip"))
    require(len(archives) == 1, "Expected one matched editor package")
    archive = archives[0]
    checksum = (directory / "SHA256SUMS.txt").read_text(encoding="utf-8").strip().split()
    require(checksum == [digest(archive), archive.name], "Downloaded editor package checksum mismatch")
    unpack = OUTPUT / "unpack"
    require(not unpack.exists(), "Editor extraction already exists")
    with zipfile.ZipFile(archive) as zipped:
        for name in zipped.namelist():
            require((unpack / name).resolve().is_relative_to(unpack.resolve()), "Editor ZIP contains an escaping path")
        require(zipped.testzip() is None, "Editor package ZIP failed its CRC check")
        zipped.extractall(unpack)
    manifests = list(unpack.glob("*/BUILD-INFO.json"))
    require(len(manifests) == 1, "Expected one editor build manifest")
    manifest = json.loads(manifests[0].read_text(encoding="utf-8"))
    require(manifest["source_commit"] == commit, "Editor artifact comes from another source revision")
    require(manifest["preview_version"] == preview.PREVIEW_VERSION, "Editor preview version differs from the requested package")
    require(len(manifest["smoke_checks"]) == 5 and all(check["exit_code"] == 0 for check in manifest["smoke_checks"]), "Editor did not pass all five original smoke checks")
    name = f"UGN-Engine-{preview.PREVIEW_VERSION}-windows-x86_64-with-exports"
    package = OUTPUT / name
    require(not package.exists(), "Final package already exists")
    shutil.move(str(manifests[0].parent), package)
    shutil.rmtree(unpack)
    return package, manifest


def verify_exports():
    commit, _ = preview.source_identity()
    OUTPUT.mkdir(parents=True, exist_ok=True)
    package, manifest = extract_editor(commit)
    configuration = template_version(manifest["executable_version_output"], commit)
    template_dir = package / "editor_data/export_templates" / configuration
    template_dir.mkdir(parents=True)
    components = []
    for target in TARGETS:
        directory = INPUTS / target
        receipt = verify_component(directory, commit, target)
        require(receipt["version_output"] == manifest["executable_version_output"], "Editor and template compiled versions differ")
        for filename in receipt["files"]:
            source, destination = directory / filename, template_dir / filename
            if destination.exists():
                require(digest(source) == digest(destination), f"Template builds disagree about shared runtime {filename}")
            else:
                shutil.copy2(source, destination)
        components.append(receipt)
    (template_dir / "version.txt").write_text(configuration + "\n", encoding="utf-8")
    shutil.copy2(package / "LICENSE.md", template_dir / "LICENSE.md")
    shutil.copytree(package / "licenses", template_dir / "licenses")
    (template_dir / "UGN-TEMPLATE-INFO.json").write_text(json.dumps(components, indent=2) + "\n", encoding="utf-8")

    examples = package / "examples"
    shutil.copytree(ROOT / "tests/ugn_export", examples)
    runner = package / "UGN-Engine.console.exe"
    results = []
    for dimension in ("2d", "3d"):
        project = examples / dimension
        source_hashes = {p.relative_to(project): digest(p) for p in project.rglob("*") if p.is_file()}
        result, _ = checked(runner, f"{dimension}-import", ["--headless", "--import", "--path", str(project)])
        results.append(result)
        run_args = ["--headless", "--fixed-fps", "60", "--quit-after", "60"]
        result, output = checked(runner, f"{dimension}-project", [*run_args, "--path", str(project)])
        check_runtime_markers(output, dimension)
        results.append(result)
        result, _ = checked(runner, f"{dimension}-reopen", ["--headless", "--editor", "--path", str(project), "--quit-after", "10"])
        results.append(result)
        for relative, expected in source_hashes.items():
            require(digest(project / relative) == expected, f"Editor opening modified a fixture source file: {dimension}/{relative}")
        for kind in ("debug", "release"):
            exported = package / "exported-examples" / dimension / kind
            exported.mkdir(parents=True)
            name = f"UGN-Export-Smoke-{dimension.upper()}"
            executable = exported / f"{name}.exe"
            result, _ = checked(runner, f"{dimension}-export-{kind}", ["--headless", "--path", str(project), f"--export-{kind}", "Windows x64", str(executable)], 300)
            results.append(result)
            preview.check_x64_pe(executable)
            require((exported / f"{name}.console.exe").is_file(), "Exporter omitted the diagnostic console wrapper")
            for filename in ("D3D12Core.dll", "d3d12SDKLayers.dll"):
                require((exported / filename).is_file(), f"Exporter omitted runtime {filename}")
            # Copy exactly the exporter's output. Never add DLLs, templates or
            # source files by hand to make an incomplete export appear to work.
            with tempfile.TemporaryDirectory(prefix="ugn-standalone-") as temp:
                isolated = Path(temp) / "game"
                require(not isolated.resolve().is_relative_to(ROOT.resolve()), "Standalone launch must be outside the source checkout")
                shutil.copytree(exported, isolated)
                require(not list(isolated.rglob("project.orblit")), "Standalone folder unexpectedly contains a source project")
                result, output = checked(isolated / f"{name}.console.exe", f"{dimension}-standalone-{kind}", run_args)
                check_runtime_markers(output, dimension)
                result.update({"outside_source_tree": True, "runtime_markers_checked": True, "exported_executable_sha256": digest(executable)})
                results.append(result)

    # Keep compatible templates, but never ship CI history, editor settings or caches.
    for item in (package / "editor_data").iterdir():
        if item.name != "export_templates":
            shutil.rmtree(item) if item.is_dir() else item.unlink()
    for dimension in ("2d", "3d"):
        for cache_name in (".orblit", ".godot"):
            shutil.rmtree(examples / dimension / cache_name, ignore_errors=True)
    manifest.update({
        "export_templates_included": True, "template_configuration": configuration,
        "template_builds": components, "game_export_tested": True,
        "headless_standalone_exports_tested": True, "interactive_gui_tested": False,
        "interactive_project_creation_tested": False, "rendered_gameplay_tested": False,
        "export_checks": results,
        "validation_scope": "Real Windows x64 debug/release exports of native 2D/3D scenes; startup and delayed GraphScript execution checked headlessly outside the editor and source tree. Interactive creation, visual rendering, controls and hardware compatibility remain unverified.",
    })
    report = json.dumps(manifest, indent=2) + "\n"
    (package / "BUILD-INFO.json").write_text(report, encoding="utf-8")
    (OUTPUT / "export-checks.json").write_text(report, encoding="utf-8")
    instructions = f"""UGN Engine {preview.PREVIEW_VERSION} — Windows x64 export development package

Extract the entire ZIP into a writable folder and open UGN-Engine.exe.
Keep the _sc_ file and editor_data/export_templates together with this editor:
they isolate these matched UGN templates from other Orblit or UGN installations.

Source revision: {commit}
Compiled export configuration: {configuration}

Both debug and release Windows x64 templates were compiled from this exact
source with the editor. Import examples/2d/project.orblit or examples/3d/project.orblit
to inspect the native Orblit scene and GraphScript fixtures. The supplied Windows
x64 preset uses these installed templates without any absolute custom-template path.

The exported-examples folders contain all four real exports, including embedded
resources and the runtime files emitted by the exporter. Open a scene's EXE for
manual graphics review, or its .console.exe to see diagnostics. Do not delete DLLs.

Automated checks verified import, headless project startup, reopening without
changing source files, both export modes, and standalone graph start/continuation
outside the editor and source tree. These are compact export smoke scenes, not
finished controllable games. The original engine functionality remains available.
Interactive project creation, save/reopen through the UI, rendering, controls,
physics correctness and real hardware behavior still need manual acceptance tests.
This unsigned development package is not a production release.

BUILD-INFO.json records exactly what passed. Original copyright, MIT license and
third-party notices remain in LICENSE.md and licenses/. No branding or engine
feature has been removed to make these checks pass.
"""
    (package / "START-HERE.txt").write_text(instructions, encoding="utf-8")
    (OUTPUT / "release-notes.md").write_text("# Windows export development validation\n\n" + instructions, encoding="utf-8")
    template_archive = OUTPUT / f"UGN-Engine-{preview.PREVIEW_VERSION}-windows-x86_64-templates.tpz"
    with zipfile.ZipFile(template_archive, "w", zipfile.ZIP_DEFLATED) as zipped:
        for path in sorted(template_dir.rglob("*")):
            if path.is_file():
                zipped.write(path, "templates/" + path.relative_to(template_dir).as_posix())
    archive = Path(shutil.make_archive(str(package), "zip", root_dir=OUTPUT, base_dir=package.name))
    for path in (archive, template_archive):
        with zipfile.ZipFile(path) as zipped:
            require(zipped.testzip() is None, f"Archive failed its CRC check: {path.name}")
    (OUTPUT / "SHA256SUMS.txt").write_text("".join(f"{digest(path)}  {path.name}\n" for path in (archive, template_archive)), encoding="utf-8")
    print(f"Passed {len(results)} export workflow checks, including four standalone Windows launches.")
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as summary:
            summary.write(f"## Matched Windows export workflow\n\nSource: `{commit}`\n\n")
            summary.write(f"{len(results)} checks passed: native 2D/3D projects imported, run, reopened, exported in debug/release, and launched headlessly outside the source checkout. Both runtime graph markers were required in every game.\n\n")
            summary.write("Editor and templates are packaged together with examples, checksums and licenses. Interactive GUI, controls and visual/GPU behavior remain unverified. No public release was published.\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    stage = commands.add_parser("stage-template")
    stage.add_argument("--target", choices=TARGETS, required=True)
    commands.add_parser("verify")
    args = parser.parse_args()
    require(sys.platform == "win32", "Export validation must execute on Windows")
    if args.command == "stage-template":
        stage_template(args.target)
    else:
        verify_exports()


if __name__ == "__main__":
    main()
