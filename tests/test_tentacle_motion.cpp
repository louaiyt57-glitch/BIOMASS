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
    std::cout << "tentacle independent motion checks passed\n";
}
