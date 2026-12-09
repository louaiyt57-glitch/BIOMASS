#include "sprite_pose_rig.h"
#include <cassert>
#include <cmath>

int main() {
    float mutant[5] = {1.4f, -2.0f, 3.2f, -2.0f, 2.0f};
    bm::constrainSpritePose(bm::MUTANT, mutant);
    const auto ml = bm::spritePoseLimits(bm::MUTANT);
    for (int i = 0; i < 5; ++i) {
        assert(mutant[i] >= ml.min[i] - 1e-6f);
        assert(mutant[i] <= ml.max[i] + 1e-6f);
    }

    float elite[5] = {0.2f, 0.4f, -0.5f, 0.1f, -0.2f};
    const float before[5] = {elite[0], elite[1], elite[2], elite[3], elite[4]};
    bm::constrainSpritePose(bm::ELITE, elite);
    for (int i = 0; i < 5; ++i) assert(std::fabs(elite[i] - before[i]) < 1e-6f);

    float contain[5] = {0, 9, -9, 9, -9};
    bm::constrainSpritePose(bm::CONTAIN, contain);
    const auto cl = bm::spritePoseLimits(bm::CONTAIN);
    for (int i = 0; i < 5; ++i) {
        assert(contain[i] >= cl.min[i] - 1e-6f);
        assert(contain[i] <= cl.max[i] + 1e-6f);
    }
    return 0;
}
