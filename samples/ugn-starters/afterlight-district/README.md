# UGN / Afterlight District

A third-person orbital station course with solid terrain, a jumpable platform, three beacon triggers, and a completion display.

## Open and play

Import this folder’s `project.orblit` in the UGN project manager, open the project, and run with F5. This is an **advanced visual development prototype**, not a validated AAA-scale urban game. The original Simple 3D starter remains unchanged. The project contains its main scene, native graph scripts, input actions, original procedural visuals, a working score/win display, and Restart/Quit controls. No asset download or third-party plug-in is required.

WASD or arrows move; Space jumps; Shift sprints; C crouches; M toggles captured mouse look; Escape releases the pointer; R restarts; Q quits. The Restart and Quit buttons work when the pointer is visible. If you jump off the deck, falling below the course returns you to the starting point.

## Make it your own

Select Player/Controller to tune Walk Speed, Jump Speed, or Sprint Scale. Move complete block parents so their meshes and collision shapes stay together. The graph includes pointer capture/release and fall recovery. Add beacons by duplicating an entire Signal and adjusting the goal in game.ograph.

`game.ograph` owns score, completion, restart and quit. `signal.ograph` reacts to the actual Area body-entered signal, marks each pickup once, hides it, and calls the game’s collect function. Scene connections are saved in `main.oscn`. Graphs open in Logic/Visual. Preserve the Event/Entry steps when experimenting: the preview’s native Add Function workflow does not yet create them for you.

The `.ograph` files are native text resources, not JSON, GDScript, or C#. The scene uses native UGN class names and `[orb_scene]` serialization. All visuals are built from standard engine geometry and UI controls; no imported image/font assets are required.

## Validation

The normal game emits `UGN_STARTER_READY:afterlight-district` after startup. This is a startup marker, not an assertion that the game was fully tested.

The separate `validation.oscn` instantiates the real game, presses/releases a movement action, checks movement and wall collision, enters each real pickup Area, checks score, checks the win flag and visible win interface, and verifies no duplicate score while remaining in the last Area. It emits `UGN_STARTER_VALIDATION_PASS:afterlight-district` and quits with exit code 0 only after these checks. Failed assertions print `UGN_STARTER_VALIDATION_FAIL:afterlight-district:<check>` and quit with code 1. A graph compile/runtime error can prevent completion, so automation must require the PASS marker as well as a successful process exit.

Example commands after building a compatible UGN editor (replace the executable path):

```powershell
& "C:\UGN\UGN-Engine.console.exe" --headless --path . --editor --import
& "C:\UGN\UGN-Engine.console.exe" --headless --path . --fixed-fps 60 --quit-after 600 res://validation.oscn
```

The files were source-reviewed while authored. Successful import, runtime, and standalone results must be established by CI or local execution; the presence of this validation scene alone does not establish a pass.

## Export

`export_presets.cfg` supplies a Windows Desktop x86_64 preset with embedded project data and console wrappers in both Debug and Release. Matching UGN export templates remain a prerequisite. Export to a folder outside the editable project, keep the complete output, and test the exported game from that output folder with no editor project beside it.

## Source and regeneration

These are original UGN starter examples. Their native format and APIs were checked against UGN source revision `a00a19449b67e1b9934b499bae549589005a8489`; later builds must validate compatibility. The repository’s license applies. Regenerate from `samples/ugn-starters/generate_starters.py` only when deliberately replacing edits to generated fixtures.

## Editing the city graphics
`AL0000`–`ALxxxx` are editable native MeshInstance3D buildings, city windows, signs and street furnishings. `City*` subresources are reused materials and meshes with roughness/metallic settings. Extra suit parts are child meshes of Player. The surrounding skyline is visual-only: the original course collider geometry remains inside the arena, and a full collision-enabled street and character animation are **future work**. Tune the actual quality settings and test real GPU performance before describing this as AAA graphics. No third-party model downloads are included.
