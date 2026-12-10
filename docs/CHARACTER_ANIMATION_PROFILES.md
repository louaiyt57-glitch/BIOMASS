# Species-specific character animation

Every enemy sprite kind has its own motion profile in `src/character_motion.h`. The profile controls gait cadence, leg and arm swing, idle sway, hover/flap, body bob, hit recoil, and attack wind-up.

| Character | Motion identity |
|---|---|
| Scientist | restrained walk and subtle idle |
| Soldier | quicker tactical stride, steadier weapon arm |
| Heavy Guard | slower, weightier steps and stronger recoil |
| Drone | compact hover with quick rotor-like arm/wing motion |
| Spider Bot | fast alternating leg cadence and low body bounce |
| Experiment | twitchier idle and irregular quick gait |
| MUTANT | heavy broad arm swing and forceful hit/attack response |
| Flying Eye | faster hover/flap cycle and larger bob |
| EYE OVERLORD / containment boss | slow heavy hover and guarded phase poses |
| EXPERIMENT PRIME / elite boss | controlled fast stride and deliberate attack/recovery |
| Barrel | remains a physics prop, not a character rig |

The three player transformation sprites keep their dedicated pose logic in `drawPlayer`; the base creature keeps its six independent tentacle motion profiles. Existing sprite pixels are not repainted by this change.

## Validation boundary

`tests/test_character_motion.cpp` checks that every kind has finite bounded parameters, that walking cadences differ, and that flying profiles are distinct. This is a logic-level test. It does not replace frame-by-frame visual review of the actual sprite pivots, seams, and animation timing.
