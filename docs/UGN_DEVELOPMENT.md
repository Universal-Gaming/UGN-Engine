# UGN Engine development plan

## Purpose and current state

UGN Engine is Universal Gaming Network's open-source game engine and editor for 2D and 3D games. Its intended workflow covers creating scenes and gameplay, running a project, building it, and exporting a standalone game. The engine is developed from [Orblit](https://github.com/ChxisB/orblit), retaining upstream source, copyright notices, and license attribution.

The inherited [engine/editor source](../engine/) and the [project website](https://universal-gaming.github.io/UGN-Engine/) are available. The UGN edition is in early development: a tested UGN editor release and a complete standalone-game export workflow are not yet confirmed. The stages below define future acceptance targets. They must not be reported as completed without corresponding build and runtime evidence.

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

Use a compact example whose expected behavior is easy to inspect: a controllable 2D object, a visible environment or obstacle, and a clear interaction or objective. Prefer project-owned or suitably licensed sample assets.

Acceptance checks:

1. Create a new project and scene in the packaged editor.
2. Import the required assets and connect gameplay logic using the supported scripting workflow.
3. Run the scene and verify controls, interactions, and the expected outcome.
4. Save the project, close the editor, and reopen the project from disk.
5. Confirm that scene structure, imported assets, script connections, and project settings are retained.
6. Export a Windows standalone game using the export configuration supported by that editor revision.
7. Launch the exported game outside the editor, check the same behavior, and exit cleanly.

Retain the example project, export configuration, source revision, and a concise result for each check. Record failures as reproduction cases instead of silently omitting them from the example.

## 3. Verify a small 3D game

Repeat the same create/run/save/reopen/export sequence with a small 3D example: a camera, simple environment, controllable object, collision, lighting, and one interaction. This checks a different set of scene, rendering, asset, and gameplay paths from the 2D example.

Verify that the exported game loads the expected geometry, materials, and other assets; responds to input; preserves the example's gameplay; and exits without a crash. Run it from its packaged location outside the development source tree so missing runtime dependencies and accidental source-path assumptions are visible.

Record the Windows version, CPU, GPU, memory, rendering settings, and package revision used for the test. A pass on one machine establishes that result for that configuration; it does not establish broad hardware coverage.

## 4. Make releases useful to creators

The isolated [Windows export validation workflow](UGN_WINDOWS_EXPORTS.md) builds
matched editor/debug/release targets and checks real native 2D/3D exports outside
the editor. Its Actions artifacts and runtime report provide evidence for the
automated portion of this stage; they do not replace the interactive acceptance
checks above. A build-only or incomplete workflow must still be reported as such.

Publish a preview only with enough information for another person to reproduce the result. Include the editor package, checksums, installation steps, source commit, and known limitations. When export templates or other runtime components are required, document and package their compatible versions.

Release notes should separate these results:

| Area | Required evidence |
| --- | --- |
| Build | Successful workflow or reproducible local build record |
| Editor startup | Actual Windows launch and diagnostic result |
| Project persistence | 2D and 3D save, close, and reopen checks |
| Standalone games | Both examples exported and launched outside the editor |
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
