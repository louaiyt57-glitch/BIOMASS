# BIOMASS character source-art pipeline

## Lossless extraction

Run from the repository root:

```bash
python3 tools/export_player_sprites.py
```

The script exports all three embedded player forms and all ten enemy sprites as
RGBA PNG files under `assets/characters/source/`. It reads the current C++
sprite arrays directly and preserves their exact dimensions, pixels, and alpha.
It does not resize, recolor, infer body parts, or create fake animation layers.

## Layer production rules

The exported PNGs are immutable source references. Create working layers in a
separate `assets/characters/layers/` directory and keep the original source PNG
beside them. The player creature must retain its original low red body, single
large eye, six individually curved tentacles with rounded dark tips, short legs,
and pixel-art outline.

For the player, author separate transparent layers only where the source pixels
support a clean separation:

- rear tentacles (individual appendages, not one palm/spoke shape);
- rear feet/legs;
- central body mass;
- eye and eyelid/highlight details;
- front feet/legs;
- front tentacles (individual appendages).

Do not invent clothing, armor, extra limbs, facial features, or a new silhouette.
Where parts overlap, preserve a small pixel overlap under the upper layer to
prevent transparent seams during rotation. Keep each pivot documented in source
pixel coordinates. Any ambiguous shared pixels stay with the body until a
reviewed mask is available; do not erase or guess them.

## Animation integration

The six live physics tentacle chains remain authoritative for reach, pinning,
and collisions. Layered sprite animation must be a rendering-only child of that
simulation, with a stable root and per-appendage pivot. Never let a visual pose
change collision geometry. Keep nearest-neighbor filtering and integer-aligned
positions for pixel art.

Enemy sprite extraction is included to make the ten original enemy source images
available for the same careful layer workflow. Their existing species-specific
cut-out renderer remains active; do not replace it with a generic humanoid rig.

## Status

- [x] Exact source sprite export tool for 3 player forms and 10 enemy types.
- [x] Source-pixel and alpha preservation in exported PNGs.
- [ ] Reviewed transparent part masks for the player.
- [ ] Per-part pivots checked against the source sprite.
- [ ] Layered player textures wired to the live render rig.
- [ ] In-engine visual seam and movement review (deferred to final QA).

The exporter itself is not a segmentation tool. Transparent part masks must be
authored and visually reviewed before they are used in the game.
