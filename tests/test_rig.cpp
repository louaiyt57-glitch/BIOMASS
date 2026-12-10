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

    // Separate appendages capture their own rest-pose bend side.
    bm::Tentacle mirrored;
    for (int i = 0; i <= bm::Tentacle::N; ++i)
        mirrored.p[i] = bm::V2(float(i) * 5.f, -std::sin(float(i) * 0.4f) * 3.f);
    bm::TentacleRig mirroredRig;
    mirroredRig.initialize(mirrored);
    assert(rig.restBendSide * mirroredRig.restBendSide < 0.f);
    const bm::V2 probeRoot(0, 0), probeTarget(40, 10);
    const bm::V2 bendA = rig.preferredBendFor(probeRoot, probeTarget);
    const bm::V2 bendB = mirroredRig.preferredBendFor(probeRoot, probeTarget);
    assert(bm::dot(bendA, bendB) < -0.99f);
    const float capturedSide = rig.restBendSide;

    // Reachable targets: verify both anchors and every fixed bone length.
    const bm::V2 root(10, 20);
    const bm::V2 targets[] = {
        bm::V2(32, -18), bm::V2(10.1f, 20), bm::V2(10, 32),
        bm::V2(35, 20), root + bm::norm(bm::V2(1, 2)) * (length - 0.5f)
    };
    for (const bm::V2& target : targets) {
        rig.solve(root, target, bm::V2(0, -1));
        assert(std::fabs(rig.totalLength - length) < 0.001f);
        assert(rig.rootError() < 0.001f);
        assert(rig.targetError() < 0.05f);
        assert(rig.maxLengthError() < 0.02f);
        assert(rig.maxTurnError() < 0.01f);
    }

    // A new physics pose must not silently redefine the rig's rest lengths.
    for (int i = 0; i <= bm::Tentacle::N; ++i)
        source.p[i] = bm::V2(float(i) * 4.f, std::cos(float(i) * 0.3f) * 5.f);
    rig.seedPose(source);
    assert(std::fabs(rig.totalLength - length) < 0.001f);
    assert(rig.restBendSide == capturedSide); // animated physics cannot flip the authored side
    rig.solve(source.p[0], source.p[bm::Tentacle::N], bm::V2(1, 0));
    assert(rig.rootError() < 0.001f);
    assert(rig.targetError() < 0.05f);
    assert(rig.maxLengthError() < 0.02f);
    assert(rig.maxTurnError() < 0.01f);

    // Stress rapid direction changes and a zero-length preferred bend vector.
    // This catches unstable normalization and endpoint drift during fast movement.
    for (int frame = 0; frame < 240; ++frame) {
        const float angle = float(frame) * 0.173f;
        const float radius = length * (0.72f + 0.08f * std::sin(angle * 0.37f));
        const bm::V2 movingTarget = root + bm::V2(std::cos(angle), std::sin(angle)) * radius;
        const bm::V2 pole = (frame % 3 == 0) ? bm::V2(0, 0)
                           : (frame % 2 == 0) ? bm::V2(0, -1) : bm::V2(1, 0);
        rig.solve(root, movingTarget, pole);
        assert(rig.rootError() < 0.001f);
        assert(rig.targetError() < 0.05f);
        assert(rig.maxLengthError() < 0.02f);
        assert(rig.maxTurnError() < 0.01f);
    }

    // Unreachable targets extend along the target direction without stretching links.
    const bm::V2 farTarget(10000, 0);
    rig.solve(bm::V2(0, 0), farTarget, bm::V2(0, 1));
    assert(rig.rootError() < 0.001f);
    assert(rig.targetError() > 1.f);
    assert(rig.maxLengthError() < 0.02f);

    std::cout << "tentacle rig checks passed\n";
}
