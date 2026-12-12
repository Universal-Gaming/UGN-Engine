# UGN / Neon District

A complete top-down collection game: recover five signals in a solid-wall arena.

## Open and play

Import this folder’s `project.orblit` in the UGN project manager, open the project, and run with F5. This is an **advanced visual development prototype**, not a verified AAA-quality art demonstration. The original Simple 2D template is preserved separately. The project contains its main scene, native graph scripts, input actions, original procedural visuals, a working score/win display, and Restart/Quit controls. No asset download or third-party plug-in is required.

WASD or arrows move; R restarts; Q or Escape quits. The visible Restart and Quit buttons also work.

## Make it your own

Change Player’s exported speed, move the wall parents, or duplicate a Signal and increase the goal in game.ograph.

`game.ograph` owns score, completion, restart and quit. `signal.ograph` reacts to the actual Area body-entered signal, marks each pickup once, hides it, and calls the game’s collect function. Scene connections are saved in `main.oscn`. Graphs open in Logic/Visual. Preserve the Event/Entry steps when experimenting: the preview’s native Add Function workflow does not yet create them for you.

The `.ograph` files are native text resources, not JSON, GDScript, or C#. The scene uses native UGN class names and `[orb_scene]` serialization. All visuals are built from standard engine geometry and UI controls; no imported image/font assets are required.

## Validation

The normal game emits `UGN_STARTER_READY:neon-district` after startup. This is a startup marker, not an assertion that the game was fully tested.

The separate `validation.oscn` instantiates the real game, presses/releases a movement action, checks movement and wall collision, enters each real pickup Area, checks score, checks the win flag and visible win interface, and verifies no duplicate score while remaining in the last Area. It emits `UGN_STARTER_VALIDATION_PASS:neon-district` and quits with exit code 0 only after these checks. Failed assertions print `UGN_STARTER_VALIDATION_FAIL:neon-district:<check>` and quit with code 1. A graph compile/runtime error can prevent completion, so automation must require the PASS marker as well as a successful process exit.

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
The `ND0000`–`NDxxxx` Polygon2D nodes are original, editable neon road, rooftop, window and sign layers. Change their colors and geometry to alter the district; the original Player, collision walls, signal Areas, HUD, and graph gameplay remain separate. No external asset download is required. For commercial-grade visuals, replace native placeholder geometry with original licensed sprite sheets, authored animation and tested graphics effects. The simple template remains unchanged.
