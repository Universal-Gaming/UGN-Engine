# Advanced UGN Engine starter templates — implementation brief

**Development status:** initial playable-scene integration committed to a development branch; Windows build/export and actual GPU fidelity are unverified. These remain visual prototypes, not production AAA templates. Preview 4 remains unchanged. Preserve the two existing template IDs, their gameplay code, exports, validation markers, and all published assets.

## Retained simple templates
- **Cosmic Collector — Simple 2D**: playable beginner example with movement, collision, collectible scoring and restart.
- **Orbital Course — Simple 3D**: playable beginner example with third-person camera, jumping, collectibles and restart.

## New template: Neon District — Advanced 2D
Build a playable, editable side-scrolling sci-fi district, not a static concept image. Require original layered sprite artwork with coherent UV/sprite-sheet assets, multi-depth parallax scenery, animated character (idle/walk/jump/land), collision, camera follow, interactable terminals, objective/score/win UI, pause, restart, and documented asset substitutions. Store art and its usage rights in the project; AI-assisted art is acceptable but must be converted to actual game-ready assets.

## New template: Afterlight District — Advanced 3D
Build an explorable, editable, visually polished third-person city street. Require modular original buildings, sidewalks and props, textured/UV-mapped models, PBR albedo/normal/roughness/metallic resources, lighting with real shadows, working camera and mouse capture/release, rigged/animated character, physical collision, a collectible/terminal objective, pause/restart/win state, and documentation for replacing meshes/materials. Use validated engine render features and performance profiles, not unsupported cinematic claims.

## Packaging and acceptance
1. Add separate project directories under `samples/ugn-starters/` with stable unique IDs and complete asset/license manifests. Preserve the existing two.
2. Embed both advanced projects in the native New Project wizard as offline editable copies, preserving the user's project name, path and renderer. Never require manually copying a starter-project folder.
3. Verify each with automated project-creation, import, F5-ready marker, real movement/collision/objective/win assertions, save/reopen, Debug and Release Windows export, and standalone launch without original project folders.
4. Capture **actual running UGN Engine frames** and visually inspect graphics/lighting, not promotional images from a different engine. Record test hardware, FPS/frame time, memory, compatibility renderer behavior and known limitations.
5. Only after these checks pass, publish a separate next preview with both original Simple templates and both Advanced templates; update website and wiki with genuine screenshots. Never overwrite Preview 4 or claim AAA-scale production was proven by a starter.

## Current integration notes

The branch includes a four-project packaging manifest, four wizard entries, separate advanced `.oscn` scene files and source graphs, and additional native project creation checks. The first pass retains the proven simple gameplay mechanic and builds city-themed detail around it. The visual art does **not** yet meet the requested AAA standard: Neon District remains top-down rather than the envisioned cinematic side-scroller, and Afterlight District's distant buildings are visual scenery rather than a fully playable city. Genuine material textures, rigged character animation and verified hardware captures are still outstanding. All shipped Preview 4 artifacts remain untouched.
