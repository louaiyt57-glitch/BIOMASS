#include "rig.h"
#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    bm::Tentacle source;
    for (int i = 0; i <= bm::Tentacle::N; ++i)
        source.p[i] = bm::V2(float(i) * 5.f, std::sin(float(i) * 0.4f) * 3.f);
    bm::TentacleRig rig;
    rig.initialize(source);
    assert(rig.initialized);
    const float length = rig.totalLength;
    const bm::V2 root(10, 20), target(32, -18);
    rig.solve(root, target, bm::V2(0, -1));
    assert(std::fabs(rig.totalLength - length) < 0.001f);
    assert(bm::len(rig.joints[0] - root) < 0.001f);
    assert(rig.maxLengthError() < 0.02f);
    // A new physics pose must not silently redefine the rig's rest lengths.
    for (int i = 0; i <= bm::Tentacle::N; ++i)
        source.p[i] = bm::V2(float(i) * 4.f, std::cos(float(i) * 0.3f) * 5.f);
    rig.seedPose(source);
    assert(std::fabs(rig.totalLength - length) < 0.001f);
    rig.solve(source.p[0], source.p[bm::Tentacle::N], bm::V2(1, 0));
    assert(rig.maxLengthError() < 0.02f);
    rig.solve(bm::V2(0, 0), bm::V2(10000, 0), bm::V2(0, 1));
    assert(bm::len(rig.joints[0]) < 0.001f);
    assert(rig.maxLengthError() < 0.02f);
    std::cout << "tentacle rig checks passed\n";
}
