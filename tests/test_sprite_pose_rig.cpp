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
    float pose[5] = {0, 0, 0, 0, 0};
    const float target[5] = {1, -1, 0.5f, 2, -2};
    bm::blendSpritePose(pose, target, 0.25f);
    for (int i = 0; i < 5; ++i) assert(std::fabs(pose[i] - target[i] * 0.25f) < 1e-6f);
    bm::blendSpritePose(pose, target, 5.f);
    for (int i = 0; i < 5; ++i) assert(std::fabs(pose[i] - target[i]) < 1e-6f);
    assert(std::fabs(bm::blendPoseAngle(0.f, 1.f, -2.f)) < 1e-6f);
    assert(std::fabs(bm::blendPoseAngle(0.f, 1.f, 2.f) - 1.f) < 1e-6f);
    assert(std::isfinite(bm::blendPoseAngle(0.f, NAN, 0.5f)));
    assert(std::isfinite(bm::blendPoseAngle(INFINITY, 1.f, 0.5f)));
    return 0;
}
