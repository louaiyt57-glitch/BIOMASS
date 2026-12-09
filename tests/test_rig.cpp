#include "rig.h"
#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    bm::Tentacle source;
    for (int i = 0; i <= bm::Tentacle::N; ++i)
        source.p[i] = bm::V2((float)i * 5.f, std::sin((float)i * 0.4f) * 3.f);

    bm::TentacleRig rig;
    rig.initialize(source);
    assert(rig.initialized);
    const float originalLength = rig.totalLength;
    rig.solve(bm::V2(10, 20), bm::V2(32, -18), bm::V2(0, -1));
    assert(std::fabs(rig.totalLength - originalLength) < 0.001f);
    assert(bm::len(rig.joints[0] - bm::V2(10, 20)) < 0.001f);
    assert(rig.maxLengthError() < 0.02f);

    // Unreachable target: chain must extend from the anchored root.
    rig.solve(bm::V2(0, 0), bm::V2(10000, 0), bm::V2(0, 1));
    assert(bm::len(rig.joints[0]) < 0.001f);
    assert(rig.maxLengthError() < 0.02f);
    std::cout << "tentacle rig checks passed\n";
}
