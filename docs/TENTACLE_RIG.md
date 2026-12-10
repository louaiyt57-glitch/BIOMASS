# BIOMASS — production roadmap and tentacle rig checkpoint

## Current checkpoint

- Branch: `feature/organic-tentacle-rig-latest`
- Base: `main` at `174976edc0ecb9e1dd0c016bc135dc47e0f4eae3`
- Previous verified checkpoint `a9bcda667edf7700fe9fa3146bacfbccf899d45b` passed GitHub Actions run `48333782295`.
- New joint-turn-limit work is committed on the current branch; CI for the latest head is pending (`48334480665`).
- Pull request remains a draft; do not merge until visual review is complete.

## What is implemented

1. Renderer-independent C++17 FABRIK-style solver using the existing `bm::Tentacle` points.
2. Six persistent player rig instances connected to the existing tentacle drawing loop.
3. Rest lengths are initialized once and retained while the current Verlet pose seeds each frame.
4. Existing physics remains authoritative for pinning and collision; the rig currently drives the rendered joint chain.
5. A headless rig test is registered with CTest, including reachable/unreachable targets, near-root targets, rest-pose seeding, and endpoint convergence checks.
6. Each chain now retains its own signed rest-bend preference and has a separate bend-strength setting.
7. A configurable maximum joint turn is enforced during the forward solve; `maxTurnError()` exposes any remaining excess for tests.
8. The 240-frame rapid-target stress test now also checks the joint-turn limit. Latest CI is pending.

## What is not complete

- No verified in-game screenshot or visual review exists yet.
- This is not a pixel-skinning/mesh deformation system. The tentacles are still rendered as tapered strokes between solved joints.
- The current turn cap is a first-pass kinematic safeguard, not a full anatomically authored curvature profile. Collision-aware rig solving is not complete.
- The character's body, eye, legs, and original sprite layers have not been converted into a complete skinned-bone animation system.
- Passing CI does not establish visual quality, gameplay feel, or release readiness.

## Non-negotiable art direction

Preserve the supplied BIOMASS creature design: compact low red body, one large eye, six distinct organic tentacles, dark rounded tips, small legs, and the existing silhouette. Do not replace the tentacles with generic tubes, palm-like spokes, or a redesigned creature. Keep the original art as the source of truth and compare every visual change against it.

## Production stages

### Stage 1 — stability baseline
- Keep the current successful CMake build and CTest result as the baseline.
- Run the project and inspect the character in motion.
- Capture a real screenshot from the running build; never substitute a generated concept image for a game capture.
- Record any solver jitter, endpoint drift, pixel shimmer, overlap, or silhouette changes.

### Stage 2 — production tentacle rig
- Define independent authored rest poses and bend preferences for all six tentacles.
- Add per-joint angle/curvature limits, stable pole handling, and deterministic behavior near straight or folded poses.
- Blend the physics pose and rig pose deliberately instead of allowing the renderer to invent a new silhouette.
- Add collision-aware targets and graceful fallback to the existing Verlet pose.
- Add stress tests for reachable/unreachable targets, endpoint anchoring, rest-length error, and rapid target changes.

### Stage 3 — original-art deformation
- Separate/prepare the original transparent tentacle artwork without repainting or changing its outline.
- Implement pixel-art-preserving mesh/skin deformation, including rounded tips and stable pixel sampling.
- Test one tentacle through all directions and extreme bends before enabling all six.
- Reject any result that changes the creature's identity or produces palm/tree-like silhouettes.

### Stage 4 — full character animation
- Add body, eye, and leg animation states: idle, locomotion, jump/fall, grab/climb, attack, hit, transformation, and death.
- Blend transitions and synchronize animation with existing gameplay physics and abilities.
- Preserve the original creature proportions and recognizable silhouette in every state.

### Stage 5 — gameplay and content polish
- Review enemy behavior, boss encounters, room pacing, combat feedback, and progression.
- Improve environments, lighting, particles, sound, UI feedback, and accessibility without destabilizing the existing game.
- Profile performance on target devices and optimize memory, draw calls, and frame pacing.

### Stage 6 — release validation
- Run automated tests and regression/fuzz suites.
- Perform real gameplay and visual QA across all floors, bosses, abilities, save/load, and failure states.
- Fix blocking issues before release; keep the PR unmerged until the user-visible result is reviewed.

## Working rule

Complete, test, and review one stage before moving to the next. Report exactly what changed, what passed, what remains unverified, and never describe a prototype or unreviewed feature as finished.


## Transformation form articulation checkpoint

The three unlocked player transformation forms now render through the existing cut-out sprite-part layout instead of rotating the entire source image as one flat rectangle. The experiment/elite, mutant, and eye/containment forms each reuse their corresponding original embedded sprite and pivot layout. The renderer animates torso lean, head, both arms, and legs for locomotion, airborne movement, attack wind-up/strike, dash, mutant rage, and the eye form's spin. Existing source artwork is retained.

This is a first articulated cut-out rig, not a deformable mesh or a true skinned bone system. It depends on the current rectangular part masks and pivot estimates in `PINFO`; visual seams and pivot accuracy still require screenshot/gameplay review. No visual approval is claimed until those screenshots are reviewed.


## Latest transformation animation work

- Added time-based pose blending for the player cut-out joints, torso lean, and vertical bob. The blend alpha is clamped and rejects non-finite values; the pose test covers these cases.
- The eye form now uses an airborne hover/flap cycle rather than the same ground-running gait as the other forms.
- The eye form's blade spin animates its arm parts while keeping the main body readable instead of rotating the entire creature sprite through 360 degrees.
- The elite form's blade-storm and haste states now have dedicated arm/torso poses.
- The mutant form's shockwave ability now raises a timed wind-up/impact pose and resets cleanly when switching forms.
- Bosses retain their existing source art and now use per-boss pose constraints plus distinct elite/containment phase poses.

These are procedural cut-out animations over the existing part rectangles, not a complete hierarchical bone/skin system. Automated build/test status must be read from the latest workflow run; visual seam/pivot QA remains outstanding.
