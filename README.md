# UGN Engine

**UGN Engine is Universal Gaming Network's 2D and 3D game engine and editor, developed from [Orblit 2.0](https://github.com/ChxisB/orblit).** Its workflow covers creating scenes and gameplay, running projects, and exporting standalone games. Development focuses on a dependable desktop editor, an extensible engine, and improvements driven by real projects.

[Project website](https://universal-gaming.github.io/UGN-Engine/) · [Wiki](https://universal-gaming.github.io/UGN-Engine/#wiki) · [Starter projects](https://universal-gaming.github.io/UGN-Engine/#wiki/starter-projects) · [Download Windows preview](https://universal-gaming.github.io/UGN-Engine/#downloads) · [Development plan](docs/UGN_DEVELOPMENT.md)

## Current stage

UGN Engine is in early development, with **Windows x64** as its first packaged platform. The inherited engine version is **Orblit 2.0 (`2.0.0-stable`)**; the UGN package version for Preview 3 is **`0.1.0-preview.3`**. Use the website's download panel for published builds and their release notes.

For Preview 3, the packaging workflow builds the editor and matching Windows x64 **debug and release export runtimes from the same source commit**. Its package layout includes preinstalled runtimes, runtime DLLs, license notices, and two complete games available directly in **New project → Pick a template**:

- **Cosmic Collector (2D):** a signal-collection game with movement, obstacles, and a completion screen.
- **Orbital Course (3D):** a beacon course with movement, jumping, collision, and a completion screen.

Choose a game template, select **Next: Details**, enter your project name and location, then choose **Next: Renderer**. Select a renderer, choose **Next: Create**, review the summary, and select **Create project**. Press **F5** to play your editable copy. The templates work offline and preserve your chosen project name and renderer.

The `Starter-Projects` folders remain available for opening existing examples: copy a complete folder and use **Open** (Ctrl+I) to select its `project.orblit`. Keep the package's `_sc_` marker and `editor_data/export_templates` directory intact. The [starter-project guide](https://universal-gaming.github.io/UGN-Engine/#wiki/starter-projects) covers controls, editing, and the supplied Windows export presets. Other platforms need their own matching UGN runtimes.

Publication is gated on the package checks. Each published build's `BUILD-INFO.json` and release notes record its exact source revision and completed checks: headless editor startup/import, starter gameplay assertions, Windows debug/release export, and exported-game startup with project sources unavailable. Automated renderer results are recorded separately, including inconclusive results; manual GUI and wider hardware testing remain separate work. Check that record for the version you download.

## Direction

After the first complete workflows are verified, development can expand into profiling, renderer improvements, asset handling, editor tooling, diagnostics, and extension workflows. Larger projects and additional platforms need their own measurements and validation. The [development plan](docs/UGN_DEVELOPMENT.md) defines the goals and the evidence needed to mark each stage complete.

## Explore the source

```sh
git clone https://github.com/Universal-Gaming/UGN-Engine.git
cd UGN-Engine
```

Cloning retrieves the source; it does not compile or install the editor. The [UGN Windows Preview workflow](.github/workflows/ugn-preview.yml) builds the branded editor and both Windows runtime targets, checks the packaged editor and standalone exports, and retains logs and checksums. Its workflow and [SCons setup](.github/actions/setup-scons/action.yml) record the toolchain and SDK setup; [build_engine.py](build_engine.py) defines the build options for this source revision. Confirm the result in [GitHub Actions](https://github.com/Universal-Gaming/UGN-Engine/actions) and the matching release notes.

| Location | Purpose |
| --- | --- |
| `engine/` | Engine and editor implementation |
| `external_libs/` | Third-party dependencies and their notices |
| `docs/` | Technical reference sources and the UGN development plan |
| `samples/ugn-starters/` | Editable 2D/3D starter projects and gameplay validation fixtures |
| `website/` | GitHub Pages site, integrated wiki, and download panel |
| `.github/workflows/` | Build, validation, and publishing workflows |

The current learning path follows native graph scripting and C/C++. Some older upstream guides describe an earlier C# workflow; use the current [UGN wiki](https://universal-gaming.github.io/UGN-Engine/#wiki) for onboarding.

## Contributing and reporting problems

Include the source commit or release version, operating system, reproduction steps, expected result, actual result, and relevant logs. Small example projects are useful for editor and export bugs. Performance reports should include the hardware, scene, renderer settings, and repeatable measurements. Share only assets you have permission to distribute.

For project discussion, join [UGN on Discord](https://discord.universalgaming.us). Keep proposed engine changes tied to a working example and a concrete validation result.

## Website development

The website uses static HTML, CSS, and JavaScript. From the repository root:

```sh
python -m http.server 8000 --directory website
```

Open `http://localhost:8000`. This serves the website only; it does not start the engine editor. GitHub Pages publishes the `website/` directory through `.github/workflows/website.yml` on GitHub's default project address.

## Attribution and license

UGN Engine is based on Orblit by Chris Beckett and the Orblit contributors. Preserve the original copyright notices, MIT license text, and acknowledgements in [LICENSE.md](LICENSE.md). Third-party components retain their respective licenses and notices. UGN's branding and additions do not imply affiliation with or endorsement by the upstream project.
