# UGN starter missions

Four editable native projects: two original simple missions plus two advanced visual prototypes with a cosmic visual theme. Each includes a main scene, graph scripts, input actions, original engine-generated visuals, an objective, completion state, and working restart/quit controls.

| Project | Play loop | Controls |
| --- | --- | --- |
| **Cosmic Collector** | Navigate a 2D station arena and collect five signals around solid obstacles. | WASD/arrows move; R restarts; Q/Escape quits. |
| **Orbital Course** | Explore a 3D station, jump onto a raised platform, and reach three beacons. | WASD/arrows move; Space jumps; Shift sprints; C crouches; M toggles mouse capture; Escape releases the pointer; R restarts; Q quits. |

Open either folder’s `project.orblit` through the UGN project manager. F5 runs its saved `main.oscn`. Both projects include visible Restart and Quit buttons and a completion panel, so their UI can also serve as a starting point for a small menu.

The projects use native `.oscn` scenes, `.ograph` GraphScript resources, built-in shapes, mesh resources, and UI controls. No GDScript, C#, imported artwork, external font, or third-party add-on is required. Both select the Compatibility renderer. These source files are editable independently of the generator.

## Automated validation contract

`starters.json` is the packaging manifest. It lists the project folder ID, display name, Windows executable name, exact startup marker, validation scene, and validation PASS marker.

The normal game prints `UGN_STARTER_READY:<id>` when its startup graph completes. A ready marker proves startup reached that graph; it does not prove that gameplay was tested.

Each `validation.oscn` instantiates the actual main scene and runs a separate graph that:

1. Presses and releases a real movement action and checks the resulting player position.
2. Moves toward a solid wall and checks that the body reaches it without crossing it. The 3D test also checks contact with the floor.
3. Moves into each real pickup Area and checks the score after the emitted body-entered signal.
4. Exits and re-enters the first pickup before completion and checks that it is counted only once.
5. Checks the final score, win flag, and visible completion panel.
6. Emits `UGN_STARTER_VALIDATION_PASS:<id>` and exits with code 0 after all assertions pass. An assertion failure emits `UGN_STARTER_VALIDATION_FAIL:<id>:<check>` and exits with code 1.

Require the PASS marker **and** a zero exit status. A graph compile/runtime failure may prevent the test from finishing, so also use a process timeout or frame limit. Recommended test arguments, from the project folder, are:

```text
--headless --path . --fixed-fps 60 --quit-after 600 res://validation.oscn
```

The files were source-reviewed during authoring. Runtime compatibility, gameplay validation, and standalone launch must be established by executing the relevant checks in the target build. No successful runtime result is implied by the presence of these fixtures.

## Standalone export

Each project supplies a `Windows Desktop` preset for x86_64, embedded project data, and console wrappers in Debug and Release. Matching UGN export templates are required. Export outside the source project, keep the complete output including configured D3D12 runtime sidecars, and run the exported console wrapper from that output directory. Verify the ready marker and run the validation scene against the exported executable as well.

The sample preset explicitly sets `application/export_d3d12=1` and disables the multiarchitecture Agility SDK layout so packaging can retain a predictable set of runtime files. These settings do not change the projects’ selected Compatibility renderer.

## Regeneration and review

Run `python samples/ugn-starters/generate_starters.py` from the repository root to regenerate both projects and their manifest. This deliberately overwrites the generated projects; preserve your own scene and graph edits before doing so. The generator uses only Python’s standard library and fixed random seeds for decorative stars.

Source format and API references were reviewed against UGN revision `a00a19449b67e1b9934b499bae549589005a8489`, including the native template builder, graph step catalog/runtime, text-resource loader, Stage, Input, physics bodies, and controller module. The repository’s license applies to these original examples.

## New project integration: advanced visual prototypes

**Neon District** and **Afterlight District** are separately editable projects derived from the original tested gameplay structure. They add city-themed procedural scene detail while keeping actual collision, controls and win conditions. These scenes are preliminary, **not AAA-quality**, and their appearance must be validated on actual graphics hardware. Do not publish a new download until editor and standalone export checks are green.

`generate_starters.py` continues to regenerate only the two simple projects and preserves the advanced manifest entries. New premium scenes are independently authored, not regenerated by that original script; always back them up before editing and do not claim they are output of that script.
