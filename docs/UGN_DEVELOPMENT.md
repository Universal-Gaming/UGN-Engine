# UGN Engine development plan

## Purpose and current state

UGN Engine is Universal Gaming Network's game engine and editor for 2D and 3D games. Its workflow covers creating scenes and gameplay, running a project, and exporting a standalone game. The engine is developed from [Orblit 2.0](https://github.com/ChxisB/orblit), retaining upstream source, copyright notices, and license attribution.

The current packaging work targets **UGN `0.1.0-preview.3`** on the inherited **`2.0.0-stable`** engine core. The Windows workflow builds the editor and matching debug/release export runtimes from one source commit. Preview 3 adds **Cosmic Collector (2D)** and **Orbital Course (3D)** directly to the native New project wizard. Each creates an independent editable game using the chosen name, folder, and renderer. The package retains the [starter folders](../samples/ugn-starters/) and provides separate standalone-game and export-template archives.

Published packages are listed on the [main site's download panel](https://universal-gaming.github.io/UGN-Engine/#downloads); onboarding is in the [integrated wiki](https://universal-gaming.github.io/UGN-Engine/#wiki) and [starter-project guide](https://universal-gaming.github.io/UGN-Engine/#wiki/starter-projects). Publication remains gated on the package checks. Each package's `BUILD-INFO.json` and release notes record its source revision and completed validation. The stages below remain acceptance criteria; mark completion only for the exact build and test configuration supported by that evidence.

The first platform target is **Windows x64**. Additional platforms and more demanding project sizes follow their own verification rather than inheriting a readiness claim from Windows.

## 1. Establish the first Windows editor

Prepare a reproducible build from a recorded source commit, using documented toolchain versions. Keep build configuration and dependencies in the repository's workflows or build scripts so the result can be repeated.

Before calling the first editor package ready for testing:

- Produce the editor executable and the runtime files it needs in a complete package.
- Verify that the packaged editor starts on Windows, reaches its project interface, and exits cleanly.
- Exercise project creation/opening and retain the editor's diagnostic output.
- Record the source commit, workflow run, toolchain, artifact name, and SHA-256 checksum.
- Document installation or extraction instructions and any prerequisites or known failures.

Compilation success and editor startup are separate results. A package built successfully but not launched should be described as an untested build. Preview release notes should distinguish these states plainly.

## 2. Verify a small 2D game

Use [Cosmic Collector](../samples/ugn-starters/cosmic-collector/) for the initial 2D checks: a controllable character, solid obstacles, five collectible signals, and a completion screen. Its native graph validation fixture covers movement, collision, pickup counting, and completion. Keep the full creator workflow below as acceptance criteria alongside those automated assertions.

Acceptance checks:

1. Choose **New project → Cosmic Collector (2D)** in the packaged editor, enter a project name and location, select a renderer, and create the project. Confirm the selected settings and the generated scene, graphs, input actions, and export preset are present.
2. Import the required assets and connect gameplay logic using the supported scripting workflow.
3. Run the scene and verify controls, interactions, and the expected outcome.
4. Save the project, close the editor, and reopen the project from disk.
5. Confirm that scene structure, imported assets, script connections, and project settings are retained.
6. Export a Windows standalone game using the export configuration supported by that editor revision.
7. Launch the exported game outside the editor, check the same behavior, and exit cleanly.

Retain the example project, export configuration, source revision, and a concise result for each check. Record failures as reproduction cases instead of silently omitting them from the example.

## 3. Verify a small 3D game

Repeat the same create/run/save/reopen/export sequence by choosing **Orbital Course (3D)** in New project: a camera, station environment, controllable character, collision, lighting, and three beacons. The [starter sources](../samples/ugn-starters/orbital-course/) describe the complete project. This checks a different set of scene, rendering, asset, and gameplay paths from the 2D example.

Verify that the exported game loads the expected geometry, materials, and other assets; responds to input; preserves the example's gameplay; and exits without a crash. Run it from its packaged location outside the development source tree so missing runtime dependencies and accidental source-path assumptions are visible.

Record the Windows version, CPU, GPU, memory, rendering settings, and package revision used for the test. A pass on one machine establishes that result for that configuration; it does not establish broad hardware coverage.

## 4. Make releases useful to creators

Publish a preview only with enough information for another person to reproduce the result. Include the editor package, checksums, installation steps, source commit, and known limitations. Preview 3's Windows x64 debug/release runtimes belong in `editor_data/export_templates/2.0.stable` beside the self-contained editor settings. The separate `.tpz` must contain the same runtimes, and the standalone-game ZIP must contain complete exports of both starters. Other platforms require their own matching runtime builds.

Release notes should separate these results:

| Area | Required evidence |
| --- | --- |
| Build | Successful workflow, source revision, and verified editor/runtime artifact hashes |
| Editor startup | Packaged version/help, headless import/startup, and diagnostic results |
| Native starter creation | Both cards available in New project; fresh projects preserve selected name and renderer, contain scenes/graphs/export presets, and can be created without the separate starter folders |
| Starter gameplay | Recorded assertions for movement, collision, pickups, and completion; a startup marker alone is insufficient |
| Project persistence | 2D and 3D save, close, and reopen checks |
| Standalone games | Both starters exported with debug/release runtimes and launched with their project sources unavailable |
| Rendering | Recorded automated renderer outcome, including inconclusive results; manual GUI and hardware coverage tracked separately |
| Remaining limits | Known failures, untested platforms, and unverified workflows |

The website may link published packages automatically. That link is an availability signal; the release's verification record determines which capabilities can be described as tested.

## 5. Improve the engine as project demands grow

After the basic workflows are dependable, use representative projects to choose further work:

- **Profiling:** establish repeatable scenes and capture frame times, loading times, memory use, and relevant CPU/GPU measurements. Compare the same scene and settings across revisions.
- **Renderer and asset pipeline:** address measured rendering, shader, material, import, or loading problems. Record visual changes and performance tradeoffs alongside measurements.
- **Editor tooling:** improve usability, project management, diagnostics, and documentation using the working examples and concrete creator feedback.
- **Extensions:** improve documented ways to extend the engine, integrate reusable tools, and maintain compatibility across revisions.
- **Larger projects and platforms:** expand scene complexity, world-management workflows, and export targets incrementally, with separate build and runtime acceptance checks.

These are future development goals. A claimed improvement should identify its baseline, test setup, result, and remaining limitations. Expand capability claims only as working builds and repeatable tests establish them.

## Contributor handoff

For each change, explain the problem it solves and identify the relevant source paths. Include the source commit, build result, test project, steps to reproduce, observed behavior, and logs. For visual changes, retain comparable before/after images. For performance changes, preserve the scene and measurement procedure so someone else can repeat the comparison.

Keep the inherited engine functionality and upstream attribution intact. Follow [LICENSE.md](../LICENSE.md) and each third-party component's notices when modifying or distributing source, binaries, and sample assets. Document new dependencies and any compatibility impact on existing projects.
