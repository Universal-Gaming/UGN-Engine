#!/usr/bin/env python3
"""Ship a matching Windows editor, export runtimes and tested starter games."""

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
VERSION_FILE = ROOT / "dist" / "ugn-preview-version.txt"
PREVIEW_VERSION = os.environ.get("UGN_PREVIEW_VERSION") or (
    VERSION_FILE.read_text(encoding="utf-8").strip() if VERSION_FILE.exists() else "0.1.0-preview.3"
)
LEGAL_NAME = re.compile(r"licen[cs]e|copying|copyright|notice|authors|credits|(^|[._-])ofl", re.I)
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


def template_version():
    """Mirror ORBLIT_VERSION_FULL_CONFIG, not the separate UGN product version."""
    spec = importlib.util.spec_from_file_location("engine_version", ROOT / "version.py")
    version = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(version)
    number = f"{version.major}.{version.minor}"
    if version.patch:
        number += f".{version.patch}"
    # This pipeline uses the default single-precision build for all three targets.
    return f"{number}.{version.status}{version.module_config}"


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
    require(
        (deps / "accesskit/version").read_text().strip() == "0.23.1",
        "AccessKit must match the engine's required 0.23.1 SDK",
    )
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


def digest_file(path):
    with path.open("rb") as binary:
        return hashlib.file_digest(binary, "sha256").hexdigest()


def make_archive(directory, archive):
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zipped:
        for path in sorted(directory.rglob("*")):
            if path.is_file():
                zipped.write(path, Path(directory.name) / path.relative_to(directory))
    with zipfile.ZipFile(archive) as zipped:
        require(zipped.testzip() is None, f"Generated archive failed its CRC check: {archive.name}")
    return archive


def check_compiled_identity(text, commit, target):
    require("ugn-preview" in text, f"{target} does not identify itself as a UGN preview build")
    require(f".{commit[:9]}" in text, f"{target} does not identify the expected source commit")
    require(text.strip().startswith(template_version() + "."), f"{target} has a mismatching template version")


def install_templates(package, commit):
    """Preinstall exactly the runtimes built with this editor, without a web download."""
    destination = package / "editor_data" / "export_templates" / template_version()
    destination.mkdir(parents=True)
    for kind in ("debug", "release"):
        sources = sorted((ROOT / "bin").glob(f"*.windows.template_{kind}.x86_64.exe"))
        require(len(sources) == 1, f"Expected one {kind} Windows x64 runtime, found {len(sources)}")
        gui = sources[0]
        console = gui.with_name(gui.stem + ".console.exe")
        require(console.is_file(), f"Missing console wrapper for {kind} runtime")
        for source, name in (
            (gui, f"windows_{kind}_x86_64.exe"),
            (console, f"windows_{kind}_x86_64_console.exe"),
        ):
            check_x64_pe(source)
            shutil.copy2(source, destination / name)
    # Native Windows exporter looks for architecture-suffixed runtime DLLs.
    for dll in ("D3D12Core", "d3d12SDKLayers", "WinPixEventRuntime", "libEGL", "libGLESv2"):
        source = ROOT / "bin" / f"{dll}.dll"
        if source.is_file():
            check_x64_pe(source)
            shutil.copy2(source, destination / f"{dll}.x86_64.dll")
    for source in (ROOT / "bin").glob("accesskit*.dll"):
        check_x64_pe(source)
        shutil.copy2(source, destination / "accesskit.x86_64.dll")
    for dll in ("D3D12Core.x86_64.dll", "d3d12SDKLayers.x86_64.dll"):
        require((destination / dll).is_file(), f"Missing export runtime dependency: {dll}")
    icu_data = ROOT / "external_libs" / "icu4c" / "icudt_orblit.dat"
    require(icu_data.is_file(), "Missing ICU data for standalone export")
    shutil.copy2(icu_data, destination / icu_data.name)
    (destination / "version.txt").write_text(template_version() + "\n", encoding="utf-8")
    manifest = {
        "product": "UGN Engine Windows export templates",
        "preview_version": PREVIEW_VERSION,
        "template_version": template_version(),
        "source_commit": commit,
        "files": {p.name: digest_file(p) for p in sorted(destination.iterdir()) if p.is_file()},
    }
    (destination / "UGN-TEMPLATE-INFO.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return destination


def smoke(binary, name, args, timeout=120, cwd=None, env=None):
    """Run one real process with a deadline and retain output on every outcome."""
    started = time.monotonic()
    command = [str(binary), *args]
    log = LOGS / f"{name}.txt"
    try:
        process = subprocess.Popen(
            command,
            cwd=cwd or binary.parent,
            env=env,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            errors="replace",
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
    return {
        "name": name,
        "arguments": args,
        "exit_code": 0,
        "duration_seconds": round(time.monotonic() - started, 2),
    }, clean_output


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
    staged_notices = ROOT / "out" / "ugn-preview-sdk-licenses"
    if staged_notices.is_dir():
        shutil.copytree(staged_notices, package / "licenses" / "build-sdks")
        notices += sum(p.is_file() for p in staged_notices.rglob("*"))

    # Keep this preview's settings local, including during CI smoke checks.
    # The engine recognizes an empty _sc_ file beside the executable.
    (package / "_sc_").touch()
    templates = install_templates(package, commit)
    runner = package / "UGN-Engine.console.exe"
    project = OUTPUT / "smoke-project"
    require(not project.exists(), "Smoke fixture already exists; use a clean build workspace")
    shutil.copytree(ROOT / "tests/project", project, ignore=shutil.ignore_patterns(".orblit", ".godot"))
    results = []
    result, version_text = smoke(runner, "version", ["--version"], 30)
    results.append(result)
    check_compiled_identity(version_text, commit, "editor")
    for kind in ("debug", "release"):
        result, runtime_version = smoke(
            templates / f"windows_{kind}_x86_64_console.exe", f"template-{kind}-version", ["--version"], 30
        )
        results.append(result)
        check_compiled_identity(runtime_version, commit, f"{kind} template")
        require(runtime_version.strip() == version_text.strip(), f"{kind} runtime differs from editor version")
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

    # Exercise the normal installed-template discovery path. Presets cannot
    # bypass it with custom template paths, even in the CI copies.
    starter_source = ROOT / "samples" / "ugn-starters"
    starters = json.loads((starter_source / "starters.json").read_text(encoding="utf-8"))
    require(isinstance(starters, list) and len(starters) >= 4, "Expected four playable starter projects")
    seen_ids = set()
    for starter in starters:
        require(re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*", starter["id"]), "Invalid starter folder name")
        require(starter["id"] not in seen_ids, "Duplicate starter project")
        seen_ids.add(starter["id"])
        require(re.fullmatch(r"[A-Za-z0-9_-]+\.exe", starter["executable"]), "Invalid standalone game executable name")
        require(starter.get("ready_marker"), "Starter needs a deterministic startup marker")
        preset_text = (starter_source / starter["id"] / "export_presets.cfg").read_text(encoding="utf-8")
        require(
            not re.search(r'custom_template/(?:debug|release)\s*=\s*"[^"\s]', preset_text),
            "Starter must use installed templates",
        )

    source_ignore = shutil.ignore_patterns(".orblit", ".godot", "builds", "__pycache__", "*.pyc")
    shutil.copytree(starter_source, package / "Starter-Projects", ignore=source_ignore)

    # These copies must come from the real New Project wizard in this packaged
    # editor. No source fixture is copied into the validation directories.
    wizard_projects = OUTPUT / "starter-checks"
    require(not wizard_projects.exists(), "New Project output must start empty")
    wizard_env = {**os.environ, "UGN_STARTER_TEST_OUTPUT_DIR": str(wizard_projects.resolve())}
    wizard_result, wizard_log = smoke(
        runner,
        "native-new-project-templates",
        ["--headless", "--test", "--test-case=*[UGNStarter]*"],
        timeout=180,
        cwd=ROOT,
        env=wizard_env,
    )
    for starter in starters:
        require(
            f"UGN_WIZARD_PROJECT_CREATED:{starter['id']}" in wizard_log,
            f"New Project test did not create {starter['id']}",
        )
        require(
            (wizard_projects / starter["id"] / "project.orblit").is_file(),
            f"New Project output is missing for {starter['id']}",
        )
    results.append(wizard_result)
    games_name = f"UGN-Starter-Games-{PREVIEW_VERSION}-windows-x86_64"
    games = OUTPUT / games_name
    games.mkdir()
    starter_results = []
    gui_checks = []
    headless_args = ["--headless", "--fixed-fps", "60", "--quit-after", "180"]

    def record(binary, name, args, marker=None, timeout=120, env=None, cwd=None):
        result, output = smoke(binary, name, args, timeout, env=env, cwd=cwd)
        if marker:
            require(marker in output, f"{name} never reached its required marker: {marker}")
            result["required_marker"] = marker
        result["arguments"] = [arg.replace(str(OUTPUT), "<preview-output>") for arg in args]
        results.append(result)
        return result

    for starter in starters:
        starter_id = starter["id"]
        working = wizard_projects / starter_id
        record(runner, f"{starter_id}-import", ["--headless", "--import", "--path", str(working)])
        if starter_id == "explore-city":
            record(
                runner,
                "explore-city-native-physics-map-and-save",
                ["--headless", "--test", "--test-case=*[ExploreCity]*"],
                env={**os.environ, "UGN_CITY_IMPORTED_PROJECT": str(working.resolve())},
                cwd=ROOT,
            )
        record(runner, f"{starter_id}-play-editor", ["--path", str(working), *headless_args], starter["ready_marker"])
        if starter.get("validation_scene"):
            record(
                runner,
                f"{starter_id}-gameplay-check",
                [
                    "--headless",
                    "--path",
                    str(working),
                    "--fixed-fps",
                    "60",
                    "--quit-after",
                    "600",
                    starter["validation_scene"],
                ],
                starter["validation_marker"],
            )
        for kind in ("debug", "release"):
            # Standalone outputs are outside both the source project and editor.
            export_directory = games / starter_id if kind == "release" else OUTPUT / "debug-games" / starter_id
            export_directory.mkdir(parents=True)
            executable = export_directory / starter["executable"]
            record(
                runner,
                f"{starter_id}-export-{kind}",
                ["--headless", "--path", str(working), f"--export-{kind}", "Windows Desktop", str(executable)],
                timeout=240,
            )
            require(executable.is_file(), f"{kind} export did not produce {executable.name}")
            check_x64_pe(executable)
            wrapper = executable.with_name(executable.stem + ".console.exe")
            require(wrapper.is_file(), f"{kind} export is missing its diagnostic console wrapper")
            check_x64_pe(wrapper)
            runtime_size = (templates / f"windows_{kind}_x86_64.exe").stat().st_size
            require(
                executable.stat().st_size > runtime_size or any(export_directory.glob("*.opack")),
                "Export contains no embedded or separate game resources",
            )
            # Hide source/cache between export and launch. Success must come from
            # the exported resources, without --path or an installed editor.
            hidden_source = working.with_name(starter_id + "-source-unavailable")
            working.rename(hidden_source)
            try:
                record(wrapper, f"{starter_id}-play-standalone-{kind}", headless_args, starter["ready_marker"])
            finally:
                hidden_source.rename(working)
            require(
                not any(export_directory.rglob("project.orblit")),
                "Source project accidentally copied into standalone game",
            )
            if kind == "release":
                from ugn_windows_gui_check import check_game

                gui_result = check_game(wrapper, LOGS / "gui" / starter_id, starter["ready_marker"])
                gui_checks.append({"starter": starter_id, **gui_result})
                print(f"{starter_id} GUI rendering: {gui_result['status']}")
                require(
                    gui_result["status"] != "failure", f"{starter_id} failed actual GUI runtime checks; see GUI logs"
                )
                shutil.copy2(ROOT / "LICENSE.md", export_directory / "LICENSE.md")
                shutil.copytree(package / "licenses", export_directory / "licenses")
                shutil.copy2(starter_source / starter_id / "README.md", export_directory / "README.md")
        starter_results.append({
            **starter,
            "created_by_new_project_wizard": True,
            "headless_editor_play": True,
            "windows_debug_export": True,
            "windows_release_export": True,
            "headless_standalone_play": True,
        })

    # Keep installed runtimes; remove CI settings, caches and recent-project paths.
    editor_data = package / "editor_data"
    for item in editor_data.iterdir():
        if item.name == "export_templates":
            continue
        if item.is_dir():
            shutil.rmtree(item)
        else:
            item.unlink()

    template_package = OUTPUT / "templates"
    shutil.copytree(templates, template_package)
    shutil.copy2(ROOT / "LICENSE.md", template_package / "LICENSE.md")
    shutil.copytree(package / "licenses", template_package / "licenses")
    tpz = make_archive(template_package, OUTPUT / f"UGN-Engine-{PREVIEW_VERSION}-windows-x86_64-export-templates.tpz")
    with zipfile.ZipFile(tpz) as zipped:
        require(
            [name for name in zipped.namelist() if name.endswith("version.txt")] == ["templates/version.txt"],
            "Template archive must contain exactly one native version marker",
        )

    manifest = {
        "product": "UGN Engine",
        "preview_version": PREVIEW_VERSION,
        "inherited_engine_version": core_version,
        "source_commit": commit,
        "platform": "windows-x86_64",
        "gui_executable": "UGN-Engine.exe",
        "console_executable": "UGN-Engine.console.exe",
        "code_signed": False,
        "self_contained_settings": True,
        "export_templates_included": True,
        "export_template_version": template_version(),
        "export_platforms": ["Windows x86_64"],
        "license_notice_files": notices,
        "interactive_gui_tested": False,
        "automated_gui_render_tested": all(result["status"] == "passed" for result in gui_checks),
        "automated_gui_checks": gui_checks,
        "game_export_tested": True,
        "new_project_templates_tested": True,
        "starter_projects": starter_results,
        "executable_version_output": version_text.strip(),
        "smoke_checks": results,
        "validation_scope": "Native New Project wizard creation, then Windows headless editor and gameplay checks of those created projects, debug/release exports using preinstalled runtimes, and exported game startup with project sources unavailable. Interactive graphics and hardware behavior require user testing.",
    }
    (package / "BUILD-INFO.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    readme = f"""UGN Engine {PREVIEW_VERSION} — Windows editor and starter games

Extract the entire ZIP to a writable folder, then launch UGN-Engine.exe.
Keep the included DLLs and other files beside the editor. For diagnostic console
output, launch UGN-Engine.console.exe.
Keep the included _sc_ marker and editor_data/export_templates folder. The matching
Windows debug and release runtimes are already installed; no template download or
GitHub sign-in is needed. Other settings are created locally on your first launch.

UGN preview version: {PREVIEW_VERSION}
Inherited engine version: {core_version}
Native export template version: {template_version()}
Source commit: {commit}

START CREATING
1. Open UGN-Engine.exe and choose New project.
2. Choose Cosmic Collector (2D) or Orbital Course (3D). Continue through
   Next: Details, Next: Renderer, and Next: Create, then choose Create project.
   Give it your own name and a new project folder. Each choice creates a fresh,
   editable project with scenes, visual scripts, controls and an export preset.
3. Press F5 to run the game. F8 stops it. Read the project's README for controls,
   gameplay objectives, scene structure and suggested changes.
4. Edit the scene or visual graph, save, and press F5 to try your changes.

The starter templates are embedded in the editor and work offline. You do not
need to copy or import a starter folder. Starter-Projects also contains separate
source examples for reference; Open (Ctrl+I) can import a copied project.orblit.

BUILD A STANDALONE WINDOWS GAME
1. Open Project > Export and select the supplied Windows Desktop preset.
2. Choose Export Project and a new empty output folder for your game EXE.
3. Leave Export With Debug enabled while learning; turn it off for release builds.
4. Keep every exported file together. Double-click your game EXE outside the
   editor to play. Share the complete output folder as a ZIP, including notices.
5. For a new empty project, add a Windows Desktop preset and choose x86_64.

The separate UGN-Starter-Games ZIP contains ready-exported versions of the same
games. Extract it fully and launch each game's EXE; the editor is not needed.

The Windows CI checks created both projects through the native New Project form,
imported and ran the generated projects, exported debug and
release games, then launched the exported games with their source folders hidden.
BUILD-INFO.json records the exact checks and source revision.
Interactive graphics and GPU behavior still need real hardware testing.
This unsigned preview has no Windows code-signing certificate. That is separate
from the ability to create, run or export a game. It is not a finished stable release.
Only Windows x64 export runtimes are included in this preview. Other platforms
need their own matching UGN templates. Do not mix templates from another build.

Source and release notes: https://github.com/Universal-Gaming/UGN-Engine
Website: https://universal-gaming.github.io/UGN-Engine/
Upstream engine: https://github.com/ChxisB/orblit

Original copyright and license notices are retained in LICENSE.md and licenses/.
The UGN identity does not replace the authorship of upstream engine components.
"""
    (package / "START-HERE.txt").write_text(readme, encoding="utf-8")
    (games / "START-HERE.txt").write_text(
        f"UGN starter games — {PREVIEW_VERSION}\n\n"
        "Extract this entire ZIP. Open a game folder and double-click its EXE.\n"
        "No editor or source project is needed. Each README explains the controls.\n"
        "To change a game, choose its template in the editor's New project wizard.\n"
        "These unsigned learning examples have passed Windows headless export and\n"
        "startup checks; graphics and your PC's GPU still need testing.\n\n"
        f"Source revision: {commit}\n"
        "Original engine and dependency notices are included in each game folder.\n",
        encoding="utf-8",
    )
    (games / "BUILD-INFO.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    archives = [
        make_archive(package, OUTPUT / f"{package_name}.zip"),
        make_archive(games, OUTPUT / f"{games_name}.zip"),
        tpz,
    ]
    (OUTPUT / "SHA256SUMS.txt").write_text(
        "".join(f"{digest_file(archive)}  {archive.name}\n" for archive in archives), encoding="utf-8"
    )
    (OUTPUT / "release-notes.md").write_text(
        f"# UGN Engine {PREVIEW_VERSION}\n\n"
        "A portable **Windows x64 editor preview with matching export runtimes and playable starter projects**. "
        "Extract the entire ZIP to a writable folder and open **UGN-Engine.exe**. "
        "Keep the `_sc_` marker and `editor_data/export_templates` directory. The Windows runtimes are already installed; no CI settings are shipped.\n\n"
        f"- Source revision: `{commit}`\n- Inherited engine core: `{core_version}`\n"
        f"- Native export template version: `{template_version()}`; editor and runtimes built from the same commit.\n"
        "- **New project** includes **Cosmic Collector (2D)** and **Orbital Course (3D)**. Choose one, create your project, and press **F5**.\n"
        "- Starter templates are embedded in the app and work offline; no manual folder copying is required.\n"
        "- Native wizard checks create the actual projects used in the gameplay and export tests.\n"
        "- Windows debug and release exports checked for both starters.\n"
        "- Exported game startup checked with the original project folders unavailable.\n"
        "- Separate **UGN-Starter-Games** ZIP contains the exported games, playable without installing the editor.\n"
        "- Separate `.tpz` provides the same Windows runtimes for manual reinstall if needed.\n"
        "- Original engine license and third-party notices included.\n"
        "- SHA-256 checksums supplied for every ZIP and TPZ.\n\n"
        "**Testing scope:** This is unsigned preview software for editor testing. "
        "Automated runtime checks use headless mode. Interactive rendering and GPU behavior still need testing on real hardware. "
        "Windows x64 is the included standalone export target; templates for other platforms are not included.\n",
        encoding="utf-8",
    )
    print(json.dumps(manifest, indent=2))
    for archive in archives:
        print(f"Created {archive.name} ({archive.stat().st_size:,} bytes), SHA-256 {digest_file(archive)}")
    if os.environ.get("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
            output.write(f"preview-version={PREVIEW_VERSION}\npackage-name={package_name}\n")
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as summary:
            summary.write(f"## UGN Engine {PREVIEW_VERSION}\n\nSource: `{commit}`\n\n")
            summary.write(
                f"All {len(results)} checks passed, including Windows debug/release export and standalone startup for {len(starters)} starters.\n\n"
            )
            for archive in archives:
                summary.write(f"Package: `{archive.name}`\n\nSHA-256: `{digest_file(archive)}`\n\n")
            summary.write(
                "Matching Windows export runtimes included. Automated runtime checks are headless; interactive graphics require hardware testing.\n"
            )


if __name__ == "__main__":
    try:
        parser = argparse.ArgumentParser(description=__doc__)
        parser.add_argument(
            "--check-source", action="store_true", help="Validate version and source identity without compiling"
        )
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
