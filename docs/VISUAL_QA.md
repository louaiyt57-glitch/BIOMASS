# Deterministic Visual QA

The screenshot build supports an opt-in gameplay input script. It is compiled only when
`BIOMASS_ENABLE_SCREENSHOT_TESTS=ON` and activated only when `BM_CAPTURE_SCRIPT` is set.

Example:

```sh
BM_MORPH=0 BM_CAPTURE_SCRIPT=1 BM_CAPTURE_FRAMES=360 \
  BM_CAPTURE_EVERY=45 BM_CAPTURE=/tmp/biomass-movement.png \
  xvfb-run -a ./build/biomass
```

The script cycles through eight 45-frame phases: neutral/idle, horizontal movement,
movement with jump, attack pulses, grab pulse, ability pulse while moving, reverse
movement, and eat pulse. Captures are sampled at fixed frame intervals so changes can
be compared across commits without relying on manual keyboard input.

This is a reproducible visual inspection aid, not a gameplay simulation test and not
proof that every animation is visually correct. Review the captured PNG sequence for
foot/floor contact, silhouette integrity, limb seams, clipping, and action readability.
Normal builds and normal play are unaffected unless the screenshot-test build is used
and the environment variable is explicitly set.
