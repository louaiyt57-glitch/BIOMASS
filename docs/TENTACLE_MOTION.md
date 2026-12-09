# Independent organic tentacle motion

The creature's appendage count follows its existing evolution progression (four, then five, then six). Each active tentacle retains its own physics chain and is rendered through the existing pixel-art tapered stroke. This layer adds an independent motion profile per tentacle without changing the authored character silhouette.

## Motion response

- Each appendage has its own phase and frequency, so the six do not sway in sync.
- Idle motion adds a restrained organic curl.
- Walking increases the wave response according to horizontal speed.
- Airborne movement, attacks, dash, and rage add distinct motion intensity.
- Hit reactions add a short recoil pulse; landing adds a softer settling pulse.
- Non-finite time/speed values are sanitized so invalid state data cannot inject NaNs into the render pose.
- A pinned or grabbed tentacle reduces its decorative sway so the visible tip remains visually close to its gameplay anchor.
- The original rest-bend side is retained; the animation rotates around that authored preference instead of randomly flipping the tentacle.

## Scope and safety

The motion profile is render-side only. Existing Verlet physics remains authoritative for grabbing, pinning, collision, and gameplay targets. The original sprite art and body proportions are not repainted or redesigned.

A 90-frame state-transition stress test now sweeps six appendage profiles through mixed walking, airborne, attack, dash, rage, hit, landing, pinned, and held states. It checks finite normalized bend directions, bounded bend amounts, and per-frame direction continuity.

This is still a motion-profile and render-rig integration slice, not final visual approval. It still needs in-game frame captures across idle, run, jump, attack, dash, and pinned states, followed by review for overlap, silhouette drift, and tip alignment.
