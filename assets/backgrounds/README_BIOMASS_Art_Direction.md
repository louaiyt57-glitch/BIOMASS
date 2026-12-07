# BIOMASS — Art & Level Direction Pack

Purpose: visual handoff for Claude. These assets are level-background concepts and source-art references; they do not modify game code.

## Locked project direction
- 2D side-view pixel-art action platformer; never top-down.
- The creature begins on the highest floor and descends through the underground laboratory.
- Preserve the owner's red one-eyed creature identity, its own long controllable tentacles, and the enemy silhouettes in the supplied references.
- Use the owner's four reference images as the source of truth for character and enemy appearance. Do not redesign or replace them without approval.
- Keep gameplay readability: foreground platforms and collision surfaces must be clear; background machinery should not obscure the player or hazards.

## Proposed four-floor visual progression
1. **Floor 1 — Research Wing:** cold blue-grey sterile lab, observation glass, specimen tanks, bright ceiling strips. Entry/tutorial space; introduce Scientist, Soldier, Drone.
2. **Floor 2 — Reactor & Maintenance:** warm industrial lighting, pipes, generators, catwalks, warning stripes. Raise pressure with Heavy Guard and Spider Bot; candidate arena for the first boss encounter.
3. **Floor 3 — Bio-Containment:** red emergency lighting, overgrown organic growth, containment tubes and damaged lab equipment. Introduce Experiment, Mutant and Flying Eye; candidate arena for the second boss encounter.
4. **Floor 4 — Deep Containment:** darkest chamber, massive sealed containment gate/reactor, red vertical light and broken machinery. Final approach and final boss arena; use Containment Unit / Elite Guard according to the existing game boss definitions.

Boss placement above is a proposed staging plan, not a code change. Keep all three existing bosses and their established identities.

## Background image concepts
- `01_top_research_lab.png` — floor 1 research wing.
- `02_reactor_maintenance.png` — floor 2 reactor maintenance.
- `03_bio_containment.png` — floor 3 biological containment.
- `04_boss_containment.png` — floor 4 deep containment / final arena.

The four backgrounds were generated as a concept sheet and cropped into separate panels. They are visual direction references, not production-ready tilemaps or collision geometry. Claude should rebuild/retile them into the game's native tile scale and parallax layers, preserving the 2D side-view layout.

## Implementation notes for Claude
- Keep backgrounds separate from collision tiles and gameplay entities.
- Create parallax layers (far wall, machinery, foreground structure) and keep platforms/collision geometry authored in the existing map system.
- Use a consistent 16:9 side-view camera composition. Ensure the player silhouette and red tentacles remain readable against each floor.
- Avoid placing bright red focal lights directly behind the red player sprite; reserve strongest red contrast for hazards, boss doors, and the final chamber.
- Do not bake enemies, UI, text, or interactive objects into the background.
- Before replacing any existing art, show a screenshot and preserve the original asset.
- No game source code was changed by creating this pack.

## Source references
`00_owner_references/` contains the four original images supplied by the owner, unchanged.
