#include "tentacle_motion.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

int main() {
    bm::TentacleMotionInput idle;
    idle.time = 1.25f;
    const bm::V2 authored(0.0f, -1.0f);
    bm::V2 dirs[6];
    for (int i=0; i<6; ++i) {
        dirs[i] = bm::TentacleMotion::bendDirection(authored, i, idle);
        assert(std::fabs(bm::len(dirs[i]) - 1.f) < 0.001f);
    }
    // Each tentacle has its own phase/frequency, so they do not move as one rigid fan.
    bool differs = false;
    for (int i=1; i<6; ++i)
        if (std::fabs(dirs[i].x - dirs[0].x) > 0.005f) differs = true;
    assert(differs);

    bm::TentacleMotionInput attack = idle;
    attack.attacking = true;
    attack.moveSpeed = 120.f;
    for (int i=0; i<6; ++i) {
        const bm::V2 active = bm::TentacleMotion::bendDirection(authored, i, attack);
        assert(std::fabs(bm::len(active) - 1.f) < 0.001f);
        assert(bm::TentacleMotion::bendAmount(i, attack) >= bm::TentacleMotion::bendAmount(i, idle));
    }

    // Landing and hit reactions add a distinct recoil/settle pulse.
    bm::TentacleMotionInput impact = idle;
    impact.impact = true;
    bm::TentacleMotionInput landing = idle;
    landing.landing = true;
    assert(bm::TentacleMotion::bendAmount(0, impact) > bm::TentacleMotion::bendAmount(0, idle));
    assert(bm::TentacleMotion::bendAmount(0, landing) > bm::TentacleMotion::bendAmount(0, idle));
    const bm::V2 impactDir = bm::TentacleMotion::bendDirection(authored, 2, impact);
    const bm::V2 landingDir = bm::TentacleMotion::bendDirection(authored, 2, landing);
    assert(std::fabs(bm::len(impactDir) - 1.f) < 0.001f);
    assert(std::fabs(bm::len(landingDir) - 1.f) < 0.001f);

    // Inputs from unusual state transitions must never poison the pose with NaN/Inf.
    bm::TentacleMotionInput invalid = idle;
    invalid.time = std::numeric_limits<float>::quiet_NaN();
    invalid.moveSpeed = std::numeric_limits<float>::infinity();
    for (int i=0; i<6; ++i) {
        const bm::V2 safe = bm::TentacleMotion::bendDirection(authored, i, invalid);
        assert(std::isfinite(safe.x) && std::isfinite(safe.y));
        assert(std::isfinite(bm::TentacleMotion::bendAmount(i, invalid)));
        assert(std::fabs(bm::len(safe) - 1.f) < 0.001f);
    }

    // Invalid authored bend vectors fall back to a safe unit direction.
    const bm::V2 badAuthored(std::numeric_limits<float>::quiet_NaN(),
                             std::numeric_limits<float>::infinity());
    const bm::V2 fallback = bm::TentacleMotion::bendDirection(badAuthored, 3, idle);
    assert(std::isfinite(fallback.x) && std::isfinite(fallback.y));
    assert(std::fabs(bm::len(fallback) - 1.f) < 0.001f);

    // Negative and oversized indices clamp to the nearest authored profile.
    assert(std::fabs(bm::TentacleMotion::bendAmount(-20, idle) -
                     bm::TentacleMotion::bendAmount(0, idle)) < 0.0001f);
    assert(std::fabs(bm::TentacleMotion::bendAmount(99, idle) -
                     bm::TentacleMotion::bendAmount(5, idle)) < 0.0001f);

    bm::TentacleMotionInput pinned = attack;
    pinned.pinned = true;
    assert(bm::TentacleMotion::bendAmount(2, pinned) < bm::TentacleMotion::bendAmount(2, attack));
    bm::TentacleMotionInput held = attack;
    held.held = true;
    assert(bm::TentacleMotion::bendAmount(4, held) < bm::TentacleMotion::bendAmount(4, attack));

    bm::TentacleMotionInput dash = idle;
    dash.dashing = true;
    dash.enraged = true;
    for (int i=0; i<6; ++i) {
        const float amount = bm::TentacleMotion::bendAmount(i, dash);
        assert(amount >= 0.035f && amount <= 0.20f);
    }

    // 90-frame state-transition sweep: six independent appendages remain finite,
    // normalized, and within the authored bend envelope through mixed gameplay states.
    bm::V2 previous[6];
    bool havePrevious[6] = {};
    for (int frame=0; frame<90; ++frame) {
        bm::TentacleMotionInput state;
        state.time = float(frame) / 60.f;
        state.moveSpeed = float((frame * 17) % 240);
        state.grounded = (frame % 11) < 7;
        state.airborne = !state.grounded;
        state.attacking = (frame % 13) >= 9;
        state.dashing = (frame % 19) >= 16;
        state.enraged = (frame % 29) >= 24;
        state.impact = (frame % 23) == 0;
        state.landing = (frame % 17) == 0;
        state.pinned = (frame % 31) == 8;
        state.held = (frame % 37) == 12;
        for (int i=0; i<6; ++i) {
            const bm::V2 direction = bm::TentacleMotion::bendDirection(authored, i, state);
            const float amount = bm::TentacleMotion::bendAmount(i, state);
            assert(std::isfinite(direction.x) && std::isfinite(direction.y));
            assert(std::fabs(bm::len(direction) - 1.f) < 0.001f);
            assert(amount >= 0.035f && amount <= 0.20f);
            if (havePrevious[i]) {
                const float turn = std::fabs(std::atan2(
                    previous[i].x * direction.y - previous[i].y * direction.x,
                    bm::dot(previous[i], direction)));
                assert(turn < 0.75f);
            }
            previous[i] = direction;
            havePrevious[i] = true;
        }
    }

    std::cout << "tentacle independent motion checks passed\n";
}
