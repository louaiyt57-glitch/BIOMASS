# BIOMASS organic tentacle rig — implementation checkpoint

## Scope
This is a renderer-independent C++17 rig foundation for the existing raylib game. It does not replace the creature artwork and does not generate substitute character art. It solves the 10-segment chain already represented by `bm::Tentacle` using FABRIK while preserving each segment length and a preferred bend direction.

## Identity-preservation rules
- Keep the supplied creature silhouette, eye, body proportions, limb count, and rounded dark tentacle tips unchanged.
- Never draw all tentacles as straight radial spokes or upright palm-tree branches.
- Each of the six tentacles must have its own rest pose, bend pole, target, and animation parameters.
- Render/skinning must deform the existing original artwork/mesh; do not replace it with generic capsules or tubes.
- Keep the existing Verlet simulation as the gameplay/physics source until the new renderer path is integrated and visually validated.

## Current implementation
- `src/rig.h`: standalone FABRIK chain initialized from existing `bm::Tentacle` points.
- `tests/test_rig.cpp`: verifies root anchoring, segment-length preservation, and unreachable-target extension.
- This checkpoint is a foundation only. It is not yet wired into player rendering, touch input, collisions, or six-limb animation.

## Integration sequence
1. Validate this solver with the headless test.
2. Define six distinct organic rest poses from the actual player artwork/reference.
3. Add a render mesh/skin that follows the solved joints while preserving pixel-art edges and rounded tips.
4. Blend rig targets with the existing Verlet/pinning physics; do not remove current gameplay behavior.
5. Add idle, locomotion, climb, attack, hit, and death pose controllers.
6. Verify visually against the user's exact reference before merging.

## Build/test
Compile the test with:
```sh
g++ -O2 -std=c++17 -Isrc tests/test_rig.cpp -o test_rig && ./test_rig
```
