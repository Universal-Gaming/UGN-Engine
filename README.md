# UGN Engine

**UGN Engine is Universal Gaming Network's open-source 2D and 3D game engine and editor, developed from [Orblit](https://github.com/ChxisB/orblit).** The project is intended to support creating scenes and gameplay, running projects, building them, and exporting standalone games. Its direction includes a dependable desktop editor, an extensible engine, and improvements driven by the needs of real projects.

[Project website](https://universal-gaming.github.io/UGN-Engine/) · [Get started](https://universal-gaming.github.io/UGN-Engine/getting-started.html) · [Development plan](docs/UGN_DEVELOPMENT.md) · [Releases](https://github.com/Universal-Gaming/UGN-Engine/releases)

## Current stage

UGN Engine is in early development. The inherited engine/editor source and the project website are available. A tested UGN editor release and a complete standalone-game export workflow are not yet confirmed.

The first release target is **Windows x64**. The immediate acceptance milestones are:

1. Build and launch the UGN editor reproducibly, with a recorded source revision and diagnostics.
2. Create and run a small 2D game; save, close, and reopen its project without losing assets, scripts, or settings.
3. Repeat those checks with a small 3D game.
4. Export both examples and run the resulting games outside the editor.
5. Publish packages, checksums, test results, and known limitations together.

These are development targets. A successful source build, published website, or downloadable artifact does not by itself establish that the entire editor-to-export workflow is ready. Release notes should identify the exact checks that passed for each revision.

## Direction

After the first complete workflows are verified, development can expand into profiling, renderer improvements, asset handling, editor tooling, diagnostics, and extension workflows. Larger projects and additional platforms need their own measurements and validation. The [development plan](docs/UGN_DEVELOPMENT.md) defines the goals and the evidence needed to mark each stage complete.

## Explore the source

```sh
git clone https://github.com/Universal-Gaming/UGN-Engine.git
cd UGN-Engine
```

Cloning retrieves the source; it does not compile or install the editor. The [UGN Windows Preview workflow](.github/workflows/ugn-preview.yml) builds the branded editor, checks the renamed package, and retains build logs and checksums. Consult the [build scripts](build_engine.py) and [upstream build guide](https://orblitengine.com/docs/start/run-the-avalonia-editor/) for the toolchain and commands applicable to your source revision. Confirm the result in [GitHub Actions](https://github.com/Universal-Gaming/UGN-Engine/actions) and the matching release notes.

| Location | Purpose |
| --- | --- |
| `engine/` | Engine and editor implementation |
| `external_libs/` | Third-party dependencies and their notices |
| `docs/` | Technical reference sources and the UGN development plan |
| `website/` | GitHub Pages site, getting-started guide, and release links |
| `.github/workflows/` | Build, validation, and publishing workflows |

The current learning path follows graph scripting and C/C++. Some older upstream guides describe an earlier C# workflow; use the version guidance in [Get started](https://universal-gaming.github.io/UGN-Engine/getting-started.html#learn).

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
