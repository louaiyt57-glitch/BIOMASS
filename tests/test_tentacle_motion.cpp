#include "tentacle_motion.h"
#include <cassert>
#include <cmath>
#include <iostream>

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
