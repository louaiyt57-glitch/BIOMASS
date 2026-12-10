# BIOMASS — Organic Identity Reboot

## Owner-approved direction

This document defines the approved visual and gameplay direction for BIOMASS on the original main branch. The previous small red one-eyed creature is NOT retired or deleted: preserve its original silhouette, eye, six curved organic tentacles, small legs, and pixel-art outline. It is being repurposed as a distinct boss character. Do not merge its silhouette into the new protagonist.

The new player protagonist is a separate, larger evolving organic biomass organism inspired by the owner's gameplay reference: a low, irregular crimson living mass that can spread across floors, climb walls, extend long tendrils, gather itself into a compact moving form, and expand into a large threatening form. It should read as one organism in every state, not as a collection of unrelated monsters.

## Visual direction

- Preserve the approved side-view 2D pixel-art presentation.
- Use dense industrial laboratory architecture: catwalks, pits, observation rooms, tanks, consoles, pipes, vents, lifts, doors, machinery, and layered platforms.
- Lighting is cinematic and atmospheric: deep charcoal/black shadows, crimson practical lights, cool blue tank light, and selective violet spill.
- Backgrounds should be varied locations, not repeated copies of one containment chamber.
- The organism is the visual focal point. Use a crimson/maroon body mass, dark pixel outline, irregular organic silhouette, and many tendrils of varied length and curvature.
- Red organic fluid / biomass residue may appear as a stylized environmental effect. Avoid graphic gore.
- No generic humanoid player, no mascot face, no eight-head design, no palm/tree-shaped appendage fan, and no reuse of the retired small-creature silhouette.

## Core movement fantasy

The organism must feel continuous and alive:
1. Compact locomotion: body mass pulls itself forward while tendrils trail, brace, and probe.
2. Floor spread: body flattens and branches into several grounded tendrils that grip the surface.
3. Wall / ceiling traversal: selected tendrils seek valid anchor points; the core follows only when enough anchors are stable.
4. Reach and grab: tendrils extend, curl around geometry, attach, pull, and release with smooth easing.
5. Attack: tendrils strike with anticipation, fast extension, contact response, and elastic recovery.
6. Re-form: extended branches retract and merge back into the core without visible popping.
7. Evolution: larger forms add mass, reach, and branch complexity while retaining the same recognizable organism.

## Animation and simulation requirements

- Keep gameplay physics authoritative; visual animation must not invent collision results.
- Use a stable body root / mass center plus a variable number of appendage chains.
- Each tendril has authored root position, rest curvature, preferred bend side, length range, thickness profile, phase, and motion response.
- Use spline or constrained IK/FABRIK-style solving with per-joint turn limits, temporal smoothing, and stable pole/bend handling.
- Tendril tips need explicit states: probing, extending, anchored, pulling, striking, recoiling, and retracting.
- Anchors must validate against world geometry. Never let a tendril visually pass through a wall or floor.
- The body silhouette must deform between authored shape states; avoid simply scaling one static sprite.
- Keep nearest-neighbor sampling and integer-aligned pixel placement where appropriate. Avoid shimmer, detached parts, seams, and flickering thickness.
- Camera and lighting should support the movement readability; effects must not obscure collision surfaces or the player silhouette.

## Production asset plan

Create separate, reviewable assets rather than collages:
- Player: core silhouette states, front/rear biomass lobes, individual tendril segments/tips, contact decals, organic fluid effects, and transition frames.
- Environments: multiple distinct laboratory rooms and connected corridors, with foreground/midground/background layers and reusable tiles/props.
- Gameplay props: grabbable rails, ledges, vents, lift mechanisms, breakable panels, doors, switches, tanks, and hazards.
- Enemies and bosses: distinct silhouettes that belong to the same facility and do not imitate the protagonist. Preserve the original small one-eyed six-tentacle character as one of the bosses.
- UI: health/biomass resource, evolution indicators, ability icons, pause/settings, stage map, win/defeat screens.
- VFX: tendril impact, surface grip, biomass spread/retract, tank bubbles, steam, sparks, warning lights, and transformation effects.

Each production asset must have a clear filename, dimensions, transparency rules, intended in-game use, and a preview. A generated concept image is reference art, not a finished animation sheet or integrated game asset.

## Implementation order

1. Lock the new protagonist silhouette and its compact / spread / wall-climb / attack shape states while preserving the original creature as a separate boss.
2. Build one playable tendril end-to-end: extension, anchor validation, pull, release, collision, and smooth visual deformation.
3. Add additional tendrils only after the first is visually stable and readable.
4. Integrate body-mass deformation and transition blending.
5. Build one representative laboratory room with the approved lighting and traversal geometry.
6. Capture real in-game states at native resolution and review for silhouette, clipping, jitter, pixel shimmer, and contact.
7. Expand to the remaining rooms, enemies, bosses, props, UI, and VFX.
8. Run the full build, CTest suite, and deterministic visual QA before calling the stage complete.

## Boss assimilation and transformation

Defeating a boss must NOT immediately unlock its form. The boss leaves a consumable biomass remnant. The player must approach it and perform the consume action; only after the consume completes is that boss form unlocked. The player can then switch between the base biomass form and every assimilated boss form.

Each assimilated form needs its own authored identity and gameplay profile: movement, traversal, attacks, cooldowns, strengths, weaknesses, collision dimensions, animation state, and transition. Initial planned archetypes are tentacle/grappler, armored/tank, speed/dash, burrower, and wide-spread biomass. Map existing bosses to these archetypes only where their actual behavior supports the match; do not claim an archetype exists until implemented and tested. Persist unlocked forms safely in save-data version 2; version 1 saves migrate without losing existing statistics.

## Repository safety

- All approved production work targets the original `main` branch. Do not create another feature branch.
- Do not overwrite or merge the existing draft PR or its feature branch.
- Keep all work reviewable in commits. Do not claim an image is integrated, a rig is complete, or an animation is verified until the actual game build demonstrates it.
- Existing code is a technical starting point only; audit player-specific assumptions before reuse.
- Preserve all existing character assets unless a replacement is explicitly approved.
