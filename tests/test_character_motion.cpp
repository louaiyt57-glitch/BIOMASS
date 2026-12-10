#include "character_motion.h"
#include <cassert>
#include <cmath>

int main() {
    float phases[bm::KIND_COUNT] = {};
    for (int k = 0; k < bm::KIND_COUNT; ++k) {
        const auto kind = static_cast<bm::Kind>(k);
        const auto p = bm::characterMotionProfile(kind);
        const float values[] = {p.gaitFrequency,p.legSwing,p.armSwing,p.idleFrequency,
            p.idleSway,p.hoverFrequency,p.hoverAmplitude,p.bodyBob,p.hitRecoil,p.attackWindup};
        for (float v : values) assert(std::isfinite(v) && v >= 0.f && v <= 20.f);
        phases[k] = bm::characterMotionPhase(kind, 1.25f, 30.f);
        assert(std::isfinite(phases[k]));
        assert(std::isfinite(bm::characterMotionPhase(kind, NAN, INFINITY)));
    }
    // Walking species must not all share the same cadence.
    assert(phases[bm::HUMAN] != phases[bm::SOLDIER]);
    assert(phases[bm::SOLDIER] != phases[bm::HEAVY]);
    assert(phases[bm::SPIDER] != phases[bm::EXPERIMENT]);
    // Flying characters have hover/flap profiles; grounded humanoids do not.
    assert(bm::characterMotionProfile(bm::DRONE).hoverFrequency > 0.f);
    assert(bm::characterMotionProfile(bm::EYE).hoverAmplitude >
           bm::characterMotionProfile(bm::DRONE).hoverAmplitude);
    assert(bm::characterMotionProfile(bm::CONTAIN).hoverFrequency <
           bm::characterMotionProfile(bm::EYE).hoverFrequency);
    assert(bm::characterMotionProfile(bm::BARREL).gaitFrequency == 0.f);
    return 0;
}
