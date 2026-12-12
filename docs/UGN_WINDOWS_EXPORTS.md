# Windows export workflow development

The [UGN Windows export validation workflow](../.github/workflows/ugn-windows-exports.yml)
builds an editor and both Windows x64 game templates from one exact Git revision.
It runs on the isolated `development/windows-export-workflow` branch and can also
be requested manually. It publishes reviewable Actions artifacts only, with no
release, website, or main-branch write permission.

## What a successful run establishes

The editor keeps its original five packaged-binary checks. Separate template jobs
compile `template_debug` and `template_release` with the same architecture, single
precision, static C++ runtime, branding and renderer/accessibility dependencies.
Each template is launched for its compiled version; manifests bind the binaries
and their hashes to the source revision. An editor/template mismatch fails.

The final job installs the matching templates in the portable editor's isolated
`editor_data/export_templates/<compiled-configuration>` folder. It imports the
native [2D and 3D smoke projects](../tests/ugn_export), runs their graph scripts,
reopens them, and confirms that their authored source files were not modified.
Both projects are exported in debug and release mode using the real Windows
exporter. Each result is copied to a temporary location outside the source checkout
and launched through its own exported console wrapper, without an editor binary,
source project, `--path`, or `--main-pack` argument. No missing DLL is patched into
the output by the validation script.

Both the initial and delayed GraphScript messages must appear exactly once and in
order in every source/standalone run. The process must exit successfully without
engine errors, crashes, assertion failures or the upstream log check's failures.
This catches empty startup passes, missing resources, missing graph execution,
incompatible templates and incomplete exported runtime packages.

## Review artifacts

The final artifact contains a ZIP with the editor, matched templates already in
place, original example projects, all four exported scenes, licenses, provenance
and exact check results. A separate `.tpz` contains the same Windows templates,
their version file and licenses. SHA-256 checksums cover both archives. Logs are
retained on failure as well as success. Input artifacts are build intermediates;
only the final artifact has passed the complete export validation job.

Extract the complete ZIP into a writable directory, retain its `_sc_` marker and
`editor_data/export_templates` folder, and start `UGN-Engine.exe`. Use the supplied
Windows x64 export preset. Do not substitute upstream templates or install these
templates into an unrelated editor: compatible version labels alone do not prove
that two independently modified engine revisions match.

## What remains unverified

Headless execution does not validate the interactive editor, scene appearance,
graphics drivers, controls, physics correctness, or creating and saving a project
through the UI. The fixtures are export smoke scenes, not finished playable games.
The [development acceptance plan](UGN_DEVELOPMENT.md) still requires those separate
checks before the full creator workflow can be called ready. A workflow definition
or successful compilation alone is not an export pass; inspect the actual final
job, runtime logs and `export-checks.json` for the exact revision.
