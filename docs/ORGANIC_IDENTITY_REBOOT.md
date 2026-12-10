# BIOMASS — Organic Identity Reboot

## Owner-approved direction

This branch begins a deliberate visual and gameplay identity change for BIOMASS. The previous small red one-eyed creature design is retired as the player identity. Do not keep mixing its silhouette, head, eye, six-tentacle layout, or old layer plan into the new protagonist.

The new protagonist is a single evolving organic biomass organism inspired by the owner's gameplay reference: a low, irregular crimson living mass that can spread across floors, climb walls, extend long tendrils, gather itself into a compact moving form, and expand into a large threatening form. It should read as one organism in every state, not as a collection of unrelated monsters.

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
- Enemies and bosses: distinct silhouettes that belong to the same facility and do not imitate the protagonist.
- UI: health/biomass resource, evolution indicators, ability icons, pause/settings, stage map, win/defeat screens.
- VFX: tendril impact, surface grip, biomass spread/retract, tank bubbles, steam, sparks, warning lights, and transformation effects.

Each production asset must have a clear filename, dimensions, transparency rules, intended in-game use, and a preview. A generated concept image is reference art, not a finished animation sheet or integrated game asset.

## Implementation order

1. Lock the new protagonist silhouette and its compact / spread / wall-climb / attack shape states.
2. Build one playable tendril end-to-end: extension, anchor validation, pull, release, collision, and smooth visual deformation.
3. Add additional tendrils only after the first is visually stable and readable.
4. Integrate body-mass deformation and transition blending.
5. Build one representative laboratory room with the approved lighting and traversal geometry.
6. Capture real in-game states at native resolution and review for silhouette, clipping, jitter, pixel shimmer, and contact.
7. Expand to the remaining rooms, enemies, bosses, props, UI, and VFX.
8. Run the full build, CTest suite, and deterministic visual QA before calling the stage complete.

## Repository safety

- This reboot is isolated on `feature/biomass-organic-identity-reboot`.
- Do not overwrite or merge the existing draft PR or its feature branch.
- Keep all work reviewable in commits. Do not claim an image is integrated, a rig is complete, or an animation is verified until the actual game build demonstrates it.
- Existing code is a technical starting point only; old player-specific assumptions must be audited before reuse.
