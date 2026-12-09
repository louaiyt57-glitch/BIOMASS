# Organic tentacle rig — latest-main checkpoint

Based on the current main commit at the time this branch was created: 174976edc0ecb9e1dd0c016bc135dc47e0f4eae3.

- C++17 FABRIK chain solver initialized from the game's existing bm::Tentacle points.
- Preserves each segment's rest length and root anchor; supports arbitrary 2D targets.
- Headless test registered as CTest target `rig`.
- Existing game.h physics, player renderer, touch controls, map, enemies, morphs, and original assets are unchanged.

Important: this is the solver/test foundation, not yet a finished visible animation integration. The renderer currently draws the player's existing tentacles through its current rendering path. A proper skin/mesh that deforms the original pixels must be implemented and visually checked before calling the rig complete. Keep the original creature silhouette, six tentacle identities, dark rounded tips, and small legs unchanged. Do not replace them with generic tubes or radial spokes.

Next integration stages:
1. Build and run all CTest targets on this latest base.
2. Add six separate rig instances with rest poses derived from the actual sprite.
3. Implement a pixel-art-preserving skin/mesh for the original tentacle artwork.
4. Blend targets with existing Verlet pinning/collision logic, retaining fallback behavior.
5. Test every tentacle direction and gameplay animation against the supplied creature reference before merge.
