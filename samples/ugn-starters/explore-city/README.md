# Explore City — Free Roam

Original native UGN project: the Meridian district, a 280 meter fictional city.
This is a development preview. Renderer screenshots, performance measurements,
Android device checks and full visual acceptance are still required. The sample
does not establish AAA fidelity merely by loading or compiling.

## Play and edit

Open project.orblit in a build containing ExploreCityController3D,
ExploreCityLayout and ExploreCityMap. Let the native OBJ and SVG import finish,
then run main.oscn. All source assets are included; no network is needed.

- WASD / arrows: move, accelerate, reverse and steer.
- Shift: run. Space: jump, brake on a vehicle, or ascend in the helicopter.
- Ctrl: descend. 1 / 2 / 3 / 4: walk / car / bicycle / helicopter.
- Hold the right mouse button and drag to look. M opens the map.
- Map: drag to pan, wheel or +/- to zoom, tap/click for a destination.
- Touch controls are supplied by the native map overlay, including camera drag.

Mode changes retain the current area and reject blocked larger vehicles. Map
teleportation checks actual ground and the active collision hull, searches a
bounded nearby area, and leaves the actor in place if no safe arrival is found.

## Resource organization

- city/layout.json: authoritative layout in meters; X/Z are map X/Y.
- city/layout.ores: generated shared map/controller coordinates.
- city/world.oscn: roads, crossings, signals and four district instances.
- city/{commercial,residential,park,civic}.oscn: independently editable sections.
- assets/buildings/: reusable authored facade scenes with collision.
- assets/meshes/: original OBJ meshes and shared city.mtl PBR material library.
- assets/textures/: original concrete, brick, paving, asphalt and surface maps.
- actors/player.oscn: four replaceable visual rigs and editable collision shape.
- actors/parked_car.oscn: environmental vehicles with static collision.
- game.ograph: editable native startup graph; gameplay is in reusable C++ nodes.
- tools/generate_city.py and tools/generate_starters.py: offline layout tools.

## Change the city

Edit city/layout.json to move, remove or add a building, change street centers
or width, or add named destinations. From your created project folder run
`python tools/generate_city.py`. This uses only Python's standard library and
updates that project's world and map together. Run it with `--check` to verify
generated resources without changing them. Your project name, input settings
and export configuration are preserved. Existing project.orblit, game.ograph
and export_presets.cfg are authored inputs and remain unchanged.

From an engine checkout you can alternatively run
`python samples/ugn-starters/generate_explore_city.py --project "PATH_TO_YOUR_PROJECT"`.
Without --project the checkout tool regenerates only the checked-in sample.
Generation replaces generated geometry and scenes, so preserve
manual scene edits first. Layout JSON and existing SVG textures remain unchanged.
World roads, footprints, map and destinations are regenerated together. Missing
texture files receive the generator's original default artwork.

Buildings use the six assets listed in ARCHETYPES in the generator. Add an asset
there to create a new reusable facade and scene; the layout width/depth/height
must match its geometry. Place buildings outside the road and sidewalk corridors.
Extra district groups require an additional section in the generator's district
table. Extend bounds and street_centers together to grow the connected world.
Do not move world sections independently without updating the authoritative
layout, or their map footprints will no longer match.

To change materials, edit the material table in the generator or edit
assets/meshes/city.mtl directly, then reimport. Geometry regeneration rebuilds
city.mtl from that table. Original SVG surface textures are editable source
inputs; regeneration preserves texture edits and optimized SVG formatting.
SVG normal/roughness maps demonstrate the native PBR
import path; they are deliberately small original surfaces, not scanned assets.
Replace a vehicle Mesh under its named visual root and retain the wheel/rotor
pivots, or adjust the controller's animation paths. Collision hulls must cover
the replacement. Select Player to tune the native movement speeds in Inspector.
WalkVisual limb pivots provide procedural walking; bicycle wheels, pedals and
lean and helicopter rotor are controlled separately. No skeletal animation is
claimed. Keep gameplay flight distinct from editor free camera.

Save scenes normally and reopen the same project. A Windows Desktop export
preset is included. Android uses the same source, a lower shadow resolution and
75% render scale. Distance limits on small props reduce work; imported OBJ meshes
request native LOD/shadow mesh generation. Instancing, streaming and baked
occlusion have not been measured or claimed. More districts need an explicit
visibility/streaming budget and device profiling.

## Validation boundaries

The generator checks source geometry and resource references. Those checks do
not establish renderer output, physics behavior, FPS, memory use, touch behavior
or standalone export. Run native import, scene loading, controller tests and the
Windows/Android preview workflows. Capture actual street, intersection, facade,
car, bicycle, flight, map and editor views before accepting visual quality.

All project artwork is original and generated locally. See ATTRIBUTION.md.
