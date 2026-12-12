# Native UGN export smoke scenes

These small, original fixtures use the inherited Orblit formats: `project.orblit`,
`.oscn` scenes and `.ograph` GraphScript. They do not assume GDScript or C# support.
They are covered by the repository's MIT license.

Both projects contain a visible scene, an imported SVG, a physics body and floor,
and an actual GraphScript `_start` event. The graph prints a unique READY marker,
waits for a stage timer, and prints a TICKED marker. The export workflow requires
both exact markers in order for the source run and each standalone debug/release
run. An engine process that exits successfully without executing the graph fails.

The Windows preset uses the version-matched installed templates, embeds the game
resources, exports a diagnostic console wrapper in both modes, and asks the engine
exporter to include Direct3D 12 sidecars. The test copies only the exporter's output
to a temporary folder outside the source checkout and launches the exported EXE
through its console wrapper. It does not run an editor against an exported pack.

These are export validation scenes, not complete controllable game tutorials.
Headless execution does not establish visual quality, correct physics behavior,
interactive controls, or the editor's create/save/reopen UI workflow. Review the
supplied scene EXEs visually and complete the acceptance plan separately.
