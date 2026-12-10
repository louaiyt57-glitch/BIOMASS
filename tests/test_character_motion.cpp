#include "character_motion.h"
#include <cassert>
#include <cmath>

int main() {
    float phases[KIND_COUNT] = {};
    for (int k = 0; k < KIND_COUNT; ++k) {
        const auto kind = static_cast<Kind>(k);
        const auto p = bm::characterMotionProfile(kind);
        const float values[] = {p.gaitFrequency,p.legSwing,p.armSwing,p.idleFrequency,
            p.idleSway,p.hoverFrequency,p.hoverAmplitude,p.bodyBob,p.hitRecoil,p.attackWindup};
        for (float v : values) assert(std::isfinite(v) && v >= 0.f && v <= 20.f);
        phases[k] = bm::characterMotionPhase(kind, 1.25f, 30.f);
        assert(std::isfinite(phases[k]));
        assert(std::isfinite(bm::characterMotionPhase(kind, NAN, INFINITY)));
    }
    // Walking species must not all share the same cadence.
    assert(phases[HUMAN] != phases[SOLDIER]);
    assert(phases[SOLDIER] != phases[HEAVY]);
    assert(phases[SPIDER] != phases[EXPERIMENT]);
    // Flying characters have hover/flap profiles; grounded humanoids do not.
    assert(bm::characterMotionProfile(DRONE).hoverFrequency > 0.f);
    assert(bm::characterMotionProfile(EYE).hoverAmplitude >
           bm::characterMotionProfile(DRONE).hoverAmplitude);
    assert(bm::characterMotionProfile(CONTAIN).hoverFrequency <
           bm::characterMotionProfile(EYE).hoverFrequency);
    assert(bm::characterMotionProfile(BARREL).gaitFrequency == 0.f);
    return 0;
}
