# Independent organic tentacle motion

The six original tentacles are present from the start of the game, retain their own physics chains, and are rendered through the existing pixel-art tapered stroke. Evolution changes the creature's form and abilities, not the number of appendages. This layer adds an independent motion profile per tentacle without changing the authored character silhouette.

## Motion response

- Each appendage has its own phase and frequency, so the six do not sway in sync.
- Idle motion adds a restrained organic curl.
- Walking increases the wave response according to horizontal speed.
- Airborne movement, attacks, dash, and rage add distinct motion intensity.
- A pinned or grabbed tentacle reduces its decorative sway so the visible tip remains visually close to its gameplay anchor.
- The original rest-bend side is retained; the animation rotates around that authored preference instead of randomly flipping the tentacle.

## Scope and safety

The motion profile is render-side only. Existing Verlet physics remains authoritative for grabbing, pinning, collision, and gameplay targets. The original sprite art and body proportions are not repainted or redesigned.

This is the first motion integration slice, not final visual approval. It still needs in-game frame captures across idle, run, jump, attack, dash, and pinned states, followed by review for overlap, silhouette drift, and tip alignment.
