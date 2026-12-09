# BIOMASS — production roadmap and tentacle rig checkpoint

## Current checkpoint

- Branch: `feature/organic-tentacle-rig-latest`
- Base: `main` at `174976edc0ecb9e1dd0c016bc135dc47e0f4eae3`
- Latest verified rig commit: `f081b01adb6d578b1f6134ab7e1f3662c85e9807`
- GitHub Actions run `48302624678` completed successfully: CMake configure, game build, and CTest all passed.
- A follow-up stress-test commit is now on this branch; its CI result is pending.
- Pull request remains a draft; do not merge until visual review is complete.

## What is implemented

1. Renderer-independent C++17 FABRIK-style solver using the existing `bm::Tentacle` points.
2. Six persistent player rig instances connected to the existing tentacle drawing loop.
3. Rest lengths are initialized once and retained while the current Verlet pose seeds each frame.
4. Existing physics remains authoritative for pinning and collision; the rig currently drives the rendered joint chain.
5. A headless rig test is registered with CTest, including reachable/unreachable targets, near-root targets, rest-pose seeding, and endpoint convergence checks.
6. A deterministic 240-frame rapid-target/direction-change stress loop has been added; await its CI result before marking it verified.

## What is not complete

- No verified in-game screenshot or visual review exists yet.
- This is not a pixel-skinning/mesh deformation system. The tentacles are still rendered as tapered strokes between solved joints.
- No authored per-tentacle rest-pose assets, per-joint constraints, collision-aware rig solve, or animation state blending have been completed.
- The character's body, eye, legs, and original sprite layers have not been converted into a complete skeletal animation system.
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
