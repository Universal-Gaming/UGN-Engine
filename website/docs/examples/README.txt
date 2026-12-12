UGN Engine Preview 1 graph examples

Release: 0.1.0-preview.1 (ugn-v0.1.0-preview.1)
Source revision reviewed: a00a19449b67e1b9934b499bae549589005a8489

VALIDATION SCOPE
These examples were reviewed against the native graph resource loader,
step catalogue, callback signatures, and runtime implementation. They have
not been loaded or executed in the Windows preview during documentation
work. They are learning examples, not a record of runtime acceptance tests.
Keep an original copy before editing. Report the complete error if a file
fails to load or a described behavior differs on your machine.

FILES
hello-start.ograph
  Base type: Entity. Attach to an entity such as Main.
  Expected check: print "Hello from UGN Engine" once when the entity starts.

press-counter.ograph
  Base type: Entity. Attach to an entity such as Main.
  Expected check: Space/Enter increments count once per press and prints it.
  Reads the built-in ui_accept action with state just_pressed.

move-2d.ograph
  Base type: CharacterBody2D. Attach to a CharacterBody2D named Player.
  Requires a visible child and a collision-shape child in your scene.
  Use Floating motion mode for this top-down movement exercise.
  Expected check: arrows move the body; move_and_slide respects solid walls.
  Exported speed defaults to 260 pixels per second. No gravity or jumping
  behavior is included. Input.get_vector limits direction length to one;
  move_and_slide applies the physics time step itself.

ATTACH AND OPEN
1. Copy the desired .ograph into your project folder, beside project.orblit.
2. Select an entity with a compatible base type in the Scene dock.
3. Choose Attach Script...; set Language to GraphScript; leave Built-in
   Script off; set Path to res://hello-start.ograph (or the desired file).
4. Select Load for the existing file. Attaching replaces any prior script
   reference on that entity, so use a separate entity when appropriate.
5. Save the scene. Open the .ograph from FileSystem in Logic/Visual.
6. Check Problems; save graph edits using File > Save or Ctrl+Alt+S.
7. Run the intended scene, focus the game, observe Output, then stop with F8.
8. Save and reopen the project before considering your local check complete.

PREVIEW LIMITATIONS
Preserve each example's Event step and callback argument signature. The
native Add Function UI currently creates an empty function, while the step
palette omits entry/event/signal_received start steps. These files provide
those starts so the lesson can explain and extend an existing graph.
The input counter stores a State parameter explicitly; a newly added Input
Action may not expose this field and defaults to pressed in the runtime.
The native graph canvas does not provide the complete breakpoint workflow
shown in older upstream documentation. Use Problems and Print/Output.

FORMAT
These are native text resources beginning with:
[orb_resource type="GraphScript" format=3]
They are not JSON files. Do not save an editor-facing JSON description as
an .ograph and assume it is the same serialization format.

These files are not complete projects and do not include export templates.
They do not establish a validated standalone-game export path for Preview 1.

GUIDE
https://universal-gaming.github.io/UGN-Engine/docs/graph-scripting.html

PINNED SOURCE
https://github.com/Universal-Gaming/UGN-Engine/tree/a00a19449b67e1b9934b499bae549589005a8489/engine/modules/scripting/graph_script
https://github.com/Universal-Gaming/UGN-Engine/blob/a00a19449b67e1b9934b499bae549589005a8489/engine/editor/script/graph_script_editor.cpp
