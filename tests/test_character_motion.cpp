#include "character_motion.h"
#include "sprite_pose_rig.h"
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
    assert(phases[bm::HUMAN] != phases[bm::SOLDIER]);
    assert(phases[bm::SOLDIER] != phases[bm::HEAVY]);
    assert(phases[bm::SPIDER] != phases[bm::EXPERIMENT]);
    assert(bm::characterMotionProfile(bm::DRONE).hoverFrequency > 0.f);
    assert(bm::characterMotionProfile(bm::EYE).hoverAmplitude >
           bm::characterMotionProfile(bm::DRONE).hoverAmplitude);
    assert(bm::characterMotionProfile(bm::CONTAIN).hoverFrequency <
           bm::characterMotionProfile(bm::EYE).hoverFrequency);
    assert(bm::characterMotionProfile(bm::BARREL).gaitFrequency == 0.f);

    // Deterministic 90-frame pose sweep for every Kind. Exercise idle, gait,
    // airborne, attack, impact and hover, then constrain and smooth each pose.
    for (int k = 0; k < bm::KIND_COUNT; ++k) {
        const auto kind = static_cast<bm::Kind>(k);
        const auto profile = bm::characterMotionProfile(kind);
        const auto limits = bm::spritePoseLimits(kind);
        float smoothed[5] = {};
        float previous[5] = {};
        bool hasPrevious = false;
        bool changed = false;
        for (int frame = 0; frame < 90; ++frame) {
            const float time = float(frame) / 60.f;
            const float phase = bm::characterMotionPhase(kind, time, 17.f);
            const float wave = std::sin(phase);
            const int state = (frame / 15) % 6;
            float target[5] = {};
            target[0] = profile.idleSway * 0.5f *
                        std::sin(time * profile.idleFrequency * 0.75f);
            target[1] = profile.idleSway * std::sin(time * profile.idleFrequency);
            target[2] = -target[1];
            if (state == 1) {
                target[1] = -wave * profile.armSwing;
                target[2] = wave * profile.armSwing;
                target[3] = wave * profile.legSwing;
                target[4] = -wave * profile.legSwing;
            } else if (state == 2) {
                target[1] = 0.85f; target[2] = 1.05f;
                target[3] = 0.45f; target[4] = 0.25f;
            } else if (state == 3) {
                target[1] = -profile.attackWindup;
                target[2] = -profile.attackWindup;
                target[0] = -0.2f;
            } else if (state == 4) {
                target[1] = profile.hitRecoil;
                target[2] = profile.hitRecoil * 0.78f;
                target[0] = 0.35f;
            } else if (state == 5 && profile.hoverFrequency > 0.f) {
                const float flap = std::sin(time * profile.hoverFrequency);
                target[1] = profile.hoverAmplitude * flap;
                target[2] = -profile.hoverAmplitude * flap;
            }
            bm::constrainSpritePose(kind, target);
            bm::blendSpritePose(smoothed, target, 0.28f);
            for (int joint = 0; joint < 5; ++joint) {
                assert(std::isfinite(smoothed[joint]));
                assert(smoothed[joint] >= limits.min[joint] - 1e-5f);
                assert(smoothed[joint] <= limits.max[joint] + 1e-5f);
                if (hasPrevious)
                    assert(std::fabs(smoothed[joint] - previous[joint]) < 1.25f);
                if (std::fabs(smoothed[joint]) > 0.015f) changed = true;
                previous[joint] = smoothed[joint];
            }
            hasPrevious = true;
        }
        if (kind != bm::BARREL) assert(changed);
    }
    return 0;
}
