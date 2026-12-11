# CLAUDE.md — BIOMASS Project Master Handoff

> Read this file first, then read `docs/ORGANIC_IDENTITY_REBOOT.md`, `README.md`, `assets/MANIFEST.md`, and the relevant source/tests before changing anything.
> This is the active project brief and working contract for Claude and every coding agent.

## 1. Project identity and non-negotiable direction

**Project:** BIOMASS  
**Genre:** 2D side-view pixel-art horror/action platformer with physics-driven traversal and creature evolution.  
**Setting:** A huge underground industrial biological research facility.  
**Core fantasy:** The player is a living crimson biomass organism that crawls, spreads, reaches, grips, climbs, attacks, consumes living matter, defeats experimental bosses, and assimilates their forms.

This is NOT a top-down game, NOT a generic humanoid platformer, NOT a cute mascot game, and NOT a game whose main visual identity is a small one-eyed creature.

### Protagonist identity (approved)
- The **new protagonist** is a separate, larger, irregular crimson biomass mass.
- It should read as one continuous living organism: low and broad when crawling, compressed when moving, spreading tendrils when gripping surfaces, gathering itself when retracting, and expanding during attacks/evolution.
- It has many long organic tendrils of varied length, curvature, thickness, and timing. They must not look like a palm tree, rigid rods, evenly spaced spokes, or identical synchronized tentacles.
- It must retain a dark pixel outline and a coherent deep-red/crimson silhouette. The organism is the visual focal point.
- The user's **original small red one-eyed creature with six curved tentacles and small legs is preserved**. Do not delete or redesign it. It becomes a distinct boss/encounter, not the new player character.
- Do not silently replace either identity. Do not make a new unrelated protagonist.

### Visual world
- 2D side-view, pixel art, readable platform geometry.
- A large underground laboratory with different spaces: research wing, reactor/maintenance, bio-containment, deep containment, corridors, observation rooms, tanks, machinery, pipes, vents, lifts, catwalks, shafts, security doors, breakable panels and hazards.
- Strong cinematic layers: charcoal/near-black shadows, practical crimson emergency lights, cool blue tank illumination, restrained violet accents, sparks, steam and organic growth.
- Every region must have its own composition, lighting and props. Do not reuse the same containment-room background for every stage.
- No graphic gore. Stylized red biomass residue/effects are acceptable.
- The map may communicate routes, doors, rooms and hazards, but must not reveal hidden room contents or enemy positions in a spoiler-style overview.

### Authoritative-document rule
`docs/ORGANIC_IDENTITY_REBOOT.md` is the approved latest identity direction. It **supersedes conflicting older wording** in `assets/backgrounds/README_BIOMASS_Art_Direction.md` and old README descriptions that call the small one-eyed creature the protagonist. The older art pack remains useful for its four environment mood boards only; its old character-identity sentence is obsolete.

## 2. Current repository and technical facts

- Repository: `louaiyt57-glitch/BIOMASS`
- Production branch: `main` only.
- Engine/runtime: **C++17 + raylib 5.5 + CMake**. Do not migrate to Godot, Unity, Unreal, or another engine.
- Game logic is mostly in `src/game.h`, level data in `src/level.h`, rendering/input/audio in `src/main.cpp`, sprites in `src/sprites.h` and `src/sprites_enemies.h`, UI geometry/input helpers in `src/ui.h`.
- Tests: `tests/test_physics.cpp`, `tests/test_regression.cpp`, `tests/test_fuzz.cpp`; test helpers in `tests/arena.h`.
- Level generator/source: `tools/genlevel.py`; `src/level.h` says it is generated from level plan v7. Inspect generator before changing generated level data.
- Assets are local in the repository: four background panels in `assets/backgrounds/`, twelve WAV effects in `assets/audio/`. See `assets/MANIFEST.md`.
- Virtual design resolution is 480x270. Pixel placement uses integer/nearest-neighbor treatment.
- World grid constants: 16px tiles, 300x129 tile map. Current level data defines 28 room records, 38 door records, 2 shaft seals and 157 spawn records.
- The current four depth zones are named in code: research, reactor, biological containment, deep containment.
- CMake builds the raylib game and three headless test executables. CI workflow is `.github/workflows/build.yml`.

## 3. Current playable foundation — do not confuse with final production target

The repository is a working technical foundation, not yet a finished commercial game. Treat the following as implemented code paths that must be preserved and improved, not as proof that the entire game is production-complete.

### Player and appendages
- Base form has four tendrils initially; feeding levels can grow the count to five at level 5 and six at level 10.
- Tendril simulation uses Verlet-style chains, per-chain response variation, body-root motion inheritance, smoothing and collision checks.
- Automatic appendages search for surfaces with deterministic multi-ray probes. Anchors use cardinal tile-face normals, surface validation, slide damping and release conditions.
- Some appendages are player-aimed via touch/mouse; the player can select an individual tendril or direct free tendrils toward a point. Other appendages serve as automatic support legs.
- Do not claim full FABRIK/IK skeletal animation is integrated. It is not established as a completed production rig. The approved future goal is a stable constrained IK/FABRIK-like or spline rig with bend-side control, joint limits, collision-aware tips and smooth transitions.
- Physics is authoritative. Visual animation must never fake a grip through a wall or contradict collision state.

### Combat, objects and enemies
- The world includes humans/scientists, soldiers, heavy guards, drones, spiders and boss kinds (EXPERIMENT, MUTANT, EYE, CONTAIN, ELITE in the code's kind enum; inspect `info()` and the spawn table for exact roles and current placement).
- Bodies have state/physics for idle, fleeing, held, thrown and dead; the system includes damage, knockback, collision, impacts, limbs/parts and breakable tiles.
- Grabbing weakens bosses before they can be carried; machines are not edible and should be thrown/used as environmental objects.
- Barrels can explode and affect nearby bodies/environment. Enemies have their own attacks/AI; do not generalize every enemy into a reskinned soldier.
- Boss encounters need readable telegraphs, distinct timing, safe counterplay and separate attack identities. Preserve existing boss mechanics while improving presentation and tests.

### Feeding and evolution
- Eating ordinary edible enemies increases biomass/food progress and restores health.
- Current level thresholds are `2, 4, 7, 10, 14, 18, 23, 28, 34` consumed-value points for levels 2–10. Level 2 unlocks dash, level 3 shockwave, level 4 rage; levels 5 and 10 grow the appendage count/evolution stage.
- Tendril reach grows with every food point eaten: `World::reachFor(eaten)` = 64 + 1.35 per point, capped at `REACH_MAX` = 110 (reached at 34 points). It is recomputed on every meal and on level-up; tendril segment length follows `reach`. Eating past the cap does not lengthen tendrils.
- Killing a boss does **not** unlock its form. The player must approach the dead boss/remnant and press EAT. Only then is the form bit persisted and the form becomes selectable.
- Current boss-to-form unlock mapping in `bossFormBit()`: ELITE -> bit 1, MUTANT -> bit 2, CONTAIN -> bit 4. Current form labels/abilities in `setMorph()`: base MONSTER, EXPERIMENT/SLIM, MUTANT/MUSCLE, EYE/flying. Preserve the actual mapping unless intentionally reconciled with tests and save compatibility.
- Current save format is version 2 and persists unlocked forms. Preserve v1 migration and v2 data compatibility. Do not reset player progress casually.

### Level and audiovisual foundation
- Current map is a connected multi-zone underground facility with 28 room definitions and a large tilemap. Do not claim the map is 50 finished independent maps; that is not the current project state.
- Four background panels and 12 sound effects are present. Some rendering/effects are procedural. The four panels are a base set, not a complete final art pack.
- Touch input is present in `src/main.cpp`; on-screen controls are defined in `src/ui.h`. Android packaging/export and real-device performance still require explicit validation; Linux CI success is not Android QA.

## 4. Controls currently wired in code

### Keyboard
- Move: arrows or WASD (vertical input is also used for aim/traversal intent).
- Jump: Space.
- Grab / release / throw interaction: J.
- Eat / assimilate: K.
- Hit: L.
- Abilities: 1, 2, 3.
- Cycle unlocked form: T.
- Pause: P.

### Touch
- Left virtual joystick: movement.
- Jump, Grab, Eat, Hit, Ability 1/2/3, Form, and gear/pause buttons are on-screen.
- Touching/dragging the game world aims tendrils. The input code supports selecting a specific tendril and a mode that aims free tendrils.
- Verify the actual touch-selection behavior in `src/main.cpp` before changing UI. Keep the screen uncluttered; do not add many decorative buttons.

## 5. Recent technical work on main (Dec 10, 2026)

The latest work focused on tendril support/climbing stability:
- Collision-aware joint correction and checks along each link, including root-to-first-joint and last-joint-to-pinned-tip.
- Surface anchors use the actual cardinal face normal rather than the diagonal approach ray.
- Anchor validation samples into the supporting tile; anchors release when their support disappears.
- Root motion is carried through Verlet history so tendrils do not visually detach when the body moves.
- Stable deterministic surface-probe fan replaces random probe jitter.
- Per-tendril damping/stretch/bend variation and anchor tangential damping.
- Regression coverage for wall/floor/ceiling anchor faces, anchor release, root inheritance, and pin stability.
- Automatic-leg support classification must use the supporting surface normal. A floor support is an anchor whose normal points upward (`pinNormal.y < -0.5`); wall and ceiling anchors must not be miscounted as floor supports. This classification is critical to climbing gravity/support behavior.

Verified follow-up work (Dec 11, 2026; all three headless test suites pass and Linux CI is green on each commit):
- `28e4dd0` climb stall fix: `autoLegShouldRelease()` now also releases wall/ceiling footholds left behind the vertical climb direction (`ay`), floor anchors exempt. Regression tests drive the real `World::update` for wall-only, ceiling-only, floor-only, support removal, wall jump, ledge crossing and floor->wall->ceiling transitions.
- `5b71e5a` grip glide: `setPin()` records `tipFrom`/`grip`; the tip eases to the pin over `Tentacle::GRIP_TIME` (0.14s) instead of teleporting (was 93px/frame, 2.12x link stretch; now 16.5px, 1.27x). Hand-pinned chains keep `grip = 1`.
- `31a2f68` rest length: free tendrils size their segments to the root->target distance (12% slack), removing 140-179deg folds in idle tendrils (now <=75deg).
- Leg span follows reach: `World::legSpan(R, reach)` = max((R+3.5)*2.4, 0.80*reach) capped at 0.95*reach, used by the surface probe rays and the leg release distance. At full reach (110) legs plant up to ~75px from the body while walking (old cap ~50px).
- Free tendrils blocked early by a wall or ceiling mirror their rest target away from the surface so they drape instead of bunching (floors keep the plain clamp). Free tendril under a ceiling: 125-226 folded frames -> 0.
- Known remaining: the short pinned legs near the body can still show small zigzags (e.g. under a ceiling); the kink metric is unreliable for links under ~2px, so judge those by images.
- Measured by headless simulation only. No in-game capture, runtime visual review or Android device test has been done for any of this.

Latest known CI before the most recent support-classifier cleanup:
- Run 130 for commit `ab6fef6889a2e773905e06d6a91d454152ecbac1` completed successfully.
- The following commit `8c2b4dbde19ad68b9899cd07e31ae2deefab648a` fixes the remaining automatic-leg support count to use `isFloorAnchor()`. Its own CI must be checked before claiming it passed.
- CI URL for run 130: https://github.com/louaiyt57-glitch/BIOMASS/actions/runs/48608692669
- Never claim a gameplay playtest on a real device unless one was actually performed. CI compile + headless tests are not the same as visual/gameplay QA.

## 6. Immediate priorities for Claude

Work in this order. Do not restart the project or replace working systems.

### P0 — verify climbing correction end-to-end
1. Fetch latest `main` and inspect the exact current `stepPlayer()`, `isFloorAnchor()`, `autoLegShouldRelease()`, `setPin()`, `surfaceNormalAt()`, `pinStillAttached()`, `stepTentacles()`.
2. Check latest GitHub Actions run for latest `main`; inspect job logs if any test fails.
3. Add deterministic tests that execute actual `stepPlayer()/World::update()` for wall-only, ceiling-only and floor-only anchors. Verify gravity/support count, upward/sideways traversal intent, corner transitions (floor→wall→ceiling and reverse), and no false floor classification.
4. Add tests for immediate anchor loss after removing support, jumping/noPin, moving past a ledge, and the wall-climb stall scenario. Avoid tests that only call a helper and assume the whole movement system works.
5. Fix the smallest proven cause. Re-run all three tests and CI. Do not tune arbitrary constants without a failing reproduction.

### P1 — tendril feel and animation quality
- Once P0 is green, tune one appendage end-to-end before duplicating improvements across all chains.
- Require distinct phases and response, organic curves, elastic recoil, controlled extension, grip, pull and retraction.
- No rigid straight spokes, synchronized movement, popping, disconnected roots, ground penetration or wall clipping.
- Prefer procedural/rigged animation over hundreds of hand-drawn frames, but keep the visual style faithful to the approved reference.

### P2 — protagonist art integration
- Establish the new large biomass silhouette in actual game rendering, not only in concept art.
- Keep the old small one-eyed six-tentacle character as a separate boss.
- Build layered, reusable sprite/mesh pieces and animation states. A collage or static concept image is not a finished asset.
- Capture native-resolution in-game screenshots for review after integration.

### P3 — world, enemies and bosses
- Expand distinct rooms/biomes, environmental storytelling and traversal routes.
- Ensure each enemy/boss has unique silhouette, AI, attack telegraphs, vulnerabilities and death/remnant interaction.
- Boss assimilation must unlock a persistent playable form only after EAT. Each form must have distinct locomotion, attacks, strengths, weaknesses and transition animation.

### P4 — complete game production
- Menus/settings/accessibility, tutorial/onboarding, level pacing, checkpoints, save robustness, audio mix, VFX, balanced difficulty, endgame/credits, Android build and device QA.
- Do not call it a complete release until content, controls, performance, save/load, and full-playthrough testing are verified.

## 7. Mandatory engineering workflow

1. Work on the existing repository and **original `main` branch**. Do not create another branch, fork, parallel prototype, or duplicate project.
2. Before every file edit, fetch the latest version from `main` and use its current SHA. Never overwrite a newer edit with stale content.
3. Keep commits small, focused, and descriptive. For generated files, edit the generator/source of truth and regenerate instead of hand-editing generated output.
4. Add a regression test for every bug fix. A test must reproduce the behavior and verify the corrected behavior, not merely test a helper disconnected from the game path.
5. Run:
   - `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release`
   - `cmake --build build --parallel`
   - `ctest --test-dir build --output-on-failure`
   CI performs these on Linux.
6. Inspect the latest Actions run and its logs. A cancelled run is not a pass. A successful compile is not proof of correct gameplay.
7. For movement/render changes, capture and inspect real in-game output when a runtime is available. If no runtime/device is available, state that visual gameplay validation remains outstanding.
8. Preserve save compatibility, controls, existing character identity, map data and already-working mechanics unless a change is explicitly approved.
9. Do not claim a feature, rig, animation, Android build, or release is complete unless its files exist and the relevant validation has passed.
10. Do not wait for a full production milestone to test: validate each focused step, then continue to the next independent task. Do not bypass a failing test to move on.

## 8. Definition of done

A task is done only when:
- The change is on `main` and visible in the repository.
- A regression test covers the bug/feature.
- Build and all tests pass on the resulting commit.
- No known regression is left unexplained.
- Visual/gameplay claims are supported by an actual runtime capture/playtest, or explicitly marked unverified.
- Documentation reflects what is actually implemented, not what is merely planned.

## 9. Communication and handoff

Report briefly but concretely:
- commit SHA and files changed;
- exact tests/build run and result;
- what is implemented versus still planned;
- known risks and what was not visually verified;
- next highest-priority task.

Do not send concept-only work as a completed game update. The owner values quality, consistency with the approved character/world direction, and honest verification over rushed output.
