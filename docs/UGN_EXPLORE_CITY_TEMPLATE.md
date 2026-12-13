# UGN Engine — Explore City (High-End Free-Roam Template)

**Status:** Implementation requirements and acceptance gates only. This document does **not** mean the city template has been built, installed in either editor, rendered successfully, or released.

**Goal:** A visually compelling, genuinely playable **native UGN Engine** city exploration project shipped in the **New Project** wizard of both Windows and Android editors. This is the showcase template demonstrating what creators can build on, not another tiny collection arena with decorative cube skylines. Preserve all existing templates and already published releases.

## Design reference: Project: Extinction — Explore the City

Source: [UGN Project: Extinction Map](https://github.com/Universal-Gaming/UGN-Project-Extintion-Map/tree/main/world) and [interactive city explorer](https://universal-gaming.github.io/UGN-Project-Extintion-Map/world/). The browser project's README identifies Build #71 as its user-confirmed Working Edition. Preserve that baseline; do not change its release while building this template.

Use the **experience and interaction patterns** as a reference, not a false claim that Three.js/WebGPU projects run as native UGN Engine scenes:

- `world/js/controllers.js`: distinct person / car / cyclist / helicopter modes, third-person controls, physical movement, mode changes, and safe teleport landing.
- `world/js/nyc-map.js`: live GPS minimap, full interactive street map, player position, pan/zoom, waypoint, click/tap-to-teleport.
- `world/js/main.js`: map connection, named landmark teleports, input reset, camera reset on teleport.
- `world/js/touch-controls.js`: actual touch movement and mode-sensitive actions, not desktop buttons made smaller.
- `world/js/city-grid.js`, `world/js/road-network.js`, `world/js/buildings.js`, `world/js/building-footprints.js`: geography, street network and building representation. Study their data formats and the documented upstream/data licensing before any port.

The explorer is web/Three.js/WebGPU; UGN Engine currently uses its own native `project.orblit`, `.oscn` and `.ograph` project formats. **A WebView wrapper or a link to the browser game is not an acceptable editor template.** Adapt the reusable ideas and properly licensed data into UGN-native geometry, scenes, resources, scripts and input maps. The Project: Extinction game's future Unreal Engine project is separate.

## Template identity and delivery

- Proposed ID: `explore_city`; title: **Explore City — Free Roam (High-End 3D)**.
- A single **editable, reusable native project**, with a clear main scene, logical sub-scenes for district tiles, separate vehicle/pedestrian controllers, camera rig, map UI, assets and documentation.
- Make it discoverable through **New Project** in **both** Windows and Android editor builds. The shared native project descriptor must work across both; platform-specific input and rendering profiles may differ.
- Project copies should work offline (no runtime geodata download or external game-host dependency required for the shipped demonstration area). Avoid embedding enormous unrelated development datasets in every exported game.
- Add without replacing `Afterlight District`, `Orbital Course`, `Neon District`, `Cosmic Collector`, basic templates or existing export presets.
- Do not change already published Windows/Android Preview 5 release assets or reuse their version/tag. A **new version** is required after verification.

## Non-negotiable playable experience

### City, navigation, world
1. A **continuous traversable multi-street district**, not a walled 30 m stage or façades surrounding an obstacle course. Roads join actual intersections; sidewalks, curb cuts and walkable public spaces connect. Allow users to roam at their own pace **without collecting beacons or completing a mission**.
2. Distinct, recognizable architecture and believable street furniture: varied footprints, facades, windows, doors, signs, streetlights, parked vehicles, trees, and block details. City structures must not all look like simple untextured boxes. Use proper authored/imported geometry, textured materials, material variation, lighting, shadows and atmosphere, with appropriate LOD/culling.
3. Ground surfaces, building exteriors, curbs, vehicles and relevant obstacles have **matching collision geometry**. Prevent walking through buildings, sinking beneath streets, jumping outside a tiny collision arena, and arbitrary teleport-through-world failures.
4. Provide a connected, expandable **district tile** structure so users can add or swap neighborhoods and keep navigation/world-map coordinates aligned. Do **not** advertise full NYC or 1:1 geography unless the actual native project contains it and tests prove traversability.

### Four usable travel modes
- **Walk:** controllable third-person pedestrian; walking, running, jumping and physically grounded collisions.
- **Cycle:** visible bicycle and rider; steering, acceleration, braking, grounded travel; different handling from walking and driving.
- **Drive:** visible street vehicle, steering, acceleration, braking/reversing and collisions; camera follows the car.
- **Fly:** actual controllable aerial mode (helicopter or equivalent), ascend/descend/turn with safe altitude and grounded recovery.
- Users can switch modes at runtime and keep their current area as the travel context. Include optional free-camera for editor exploration, separate from playable vehicle/flight mode.
- Windows keyboard/mouse/gamepad and Android touch mappings are documented and actually verified. Map interaction must not fight character input.

### Map and teleport
- **Live GPS/minimap:** visible player-position/heading indicator on roads aligned with the 3D city; updates when moving, driving, cycling and flying. Not a decorative static texture.
- **Full screen world map:** open/close from a visible control, pan, zoom, see named locations, current player and waypoint.
- **Tap/click destination to teleport** with consistent map↔world coordinate transforms; support named landmark shortcuts. Load destination tiles before spawning where necessary.
- Teleport finds ground elevation and a collision-free, mode-appropriate arrival for the player/vehicle. Reject unsafe destination gracefully, never spawn inside buildings/water or underneath the street. Reset velocity and camera and update both maps.
- Map also supports adding a waypoint without forced teleport if a separate waypoint action is presented; label the actions unambiguously.

### Showcase quality and editability
- Showcase **real engine output** in screenshots/video, never renders/mockups from Blender/Unreal/the browser explorer presented as UGN Engine.
- Author scenes, building/prop resources, materials, environmental settings, control graphs and map UI so a user can move a building, modify a road, repaint a facade, add a landmark and test it using the editor.
- The project should teach creators how to replace maps, vehicles and props, edit controls and add neighborhoods; document provenance and reuse permissions for each third-party asset/data set.
- High graphical ambition is a **target**, not a verified "AAA quality" claim. Quality must be judged on actual hardware and exported games.

## Technical architecture

- **CityWorld:** root scene, directional light/environment, tiled scene manager, terrain and road/intersection graph. World-coordinate convention and map projection defined once.
- **CityDistrictTile:** cohesive native scene resource or imported mesh sections (buildings, roads, sidewalks, props and collision), independent visibility/LOD boundaries.
- **TravelModeManager:** pedestrian, bike, car and flight actors with active-mode switch, collision and mode-specific camera/input.
- **CityMap:** editable native UI, minimap and large-map views rendered from the same authoritative city-coordinate data; pointer and touch mapping, destination marker/waypoint.
- **SafeTeleport:** resolve destination tile readiness, terrain elevation, collider/vehicle clearance and valid facing; update actor and camera as one operation.
- **QualityProfiles:** Windows high/medium and Android balanced/low profiles using the engine's **verified** supported renderer, materials, limits and graphics options. Don't silently assume WebGPU/Three.js materials or shaders work in native UGN.
- **Project export:** native UGN scene/graph/project resources and platform asset formats. Keep imports deterministic, assets licensed and manifest-driven.

The existing `engine/editor/project_manager/project_template.cpp` and `project_manager_builders.py` embed native starter files into the New Project wizard. Add `explore_city` to this inventory only when every referenced native project file exists, the project opens, and its essential free-roam functionality has been tested. The Android editor needs its own verified rebuilt preview containing the new code/assets; a source change alone does not update the already published APK.

## Release gates — do not call it complete earlier

1. **Source/build checks:** native project descriptor and scene load; all imported resources resolve; correct template ID in picker; new project can be created under a custom name and copied to a new folder without relying on the original sample path; other templates still open.
2. **Playability:** F5 enter free roam; continuous travel between multiple streets; walk/cycle/drive/fly controls and collisions work; all modes recover from edges/falls; no forced objective blocks exploration.
3. **Map correctness:** icon tracks actor location/heading for every mode; pan/zoom work; map click and named landmark teleport land in valid places, reset camera/input and update location. Include automated coordinate round-trip and invalid-destination cases.
4. **Editor workflow:** edit building, light, materials and map marker; save; close and reopen; re-run and see edit persisted; duplicate/create a district tile without breaking coordinates or scene imports.
5. **Visual/performance evidence:** retain unedited UGN Engine captures of multiple street-level scenes, car/bike/flight and map view. Record real Windows GPU/driver and Android device, resolution, CPU/GPU frame times, FPS, memory, startup/streaming stalls and renderer errors. Confirm that it does not look like an undetailed cube demo.
6. **Windows release:** verify Debug and Release standalone exports, launch outside editor and check input, city collisions, map teleport and graphics. Capture logs and hashes.
7. **Android release:** build a newly versioned editor APK, install on physical arm64 hardware, open and edit the same template, run with touch controls, pan/zoom/tap map and verify actual graphics/memory limits. Android gameplay export is a separate acceptance criterion only if that export workflow exists and is tested.
8. **Documentation/release:** include controls, preview screenshots from the actual running builds, license/data attribution, known limitations and direct links. Preserve stable Preview 5 builds until replacements pass all checks.

## Implementation sequence

1. Inspect the pinned Explore the City Working Edition and catalogue exact interaction, GIS sources, runtime dependencies and licensing (done for this specification by source review; no native runtime verification).
2. Build an original or properly licensed **quality-first 3D district** with genuine road/building collision and editable native assets. Do not substitute a ring of blocky scenery.
3. Implement all four gameplay modes and the map↔world coordinate/teleport system against that same district; capture automated tests for all.
4. Expand through coherent district tiles, optimized meshes/textures, mobile graphics profiles and more landmarks without introducing fake geometry or broken roads.
5. Verify/rebuild **both** platform editors, their bundled template, and actual interactive gameplay before publishing it.

**Provenance:** Reference code is MIT-licensed per [world/LICENSE](https://github.com/Universal-Gaming/UGN-Project-Extintion-Map/blob/main/world/LICENSE); geographic datasets and third-party content have their own attribution/licensing obligations, including OSM/ODbL, NYC Open Data and USGS as documented in the source. Do not treat all map/geographic contents as automatically MIT-licensed. Do not copy Project: Extinction's game branding into a generic developer template without permission from UGN Studios.
