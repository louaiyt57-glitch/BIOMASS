# BIOMASS base player: layered character pipeline

## First implementation slice

- Added a renderer-independent joint graph for the base creature's humanoid body layers.
- Defined stable torso, head, shoulder, hand, hip, and foot joints.
- Added deterministic idle, locomotion, attack, airborne, and mirrored pose evaluation.
- Grounded feet are pinned to an explicit world-space foot anchor; the renderer must pass the collision-ground contact point, not the body center.
- Added equipment attachment transforms so body clothing, head gear, and arm armor inherit the same joint transform as their host layer.
- Added explicit layer slots and draw-order metadata for rear appendages, body, head/eye, front limbs, and equipment.

## Important current boundary

This is the tested rig/data foundation, not yet a finished visible replacement. The repository currently embeds the original player art as a flattened RGBA sprite and the supplied art pack did not contain separately-authored transparent body/limb/clothing layers. No invented replacement art is introduced here. The next implementation slice must segment/re-author the approved original design into transparent layers, then connect those textures to this joint graph and capture real in-game poses.

## Art preservation rules

Keep the original red one-eyed silhouette, compact low body, six organic curved tentacles with dark rounded tips, and small legs. Do not redesign the tentacles into spokes/palms. Keep nearest-neighbor filtering for pixel art. Clothing/armor is an overlay and must never replace or repaint the base anatomy.
