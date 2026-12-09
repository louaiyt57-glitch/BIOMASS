// BIOMASS - skeletal-style tentacle rig (C++17, renderer-independent).
// Keeps the original artwork intact: this module moves control points only;
// the renderer must skin the original tentacle texture/mesh along these points.
#pragma once
#include "game.h"
#include <array>
#include <cmath>

namespace bm {

struct TentacleRig {
    static constexpr int JOINTS = Tentacle::N;
    std::array<V2, JOINTS + 1> joints{};
    std::array<float, JOINTS> lengths{};
    V2 root{};
    V2 target{};
    V2 bendPole{0, 1};
    float totalLength = 0;
    float bend = 0.18f;
    int iterations = 12;
    bool initialized = false;

    void initialize(const Tentacle& source) {
        for (int i = 0; i <= JOINTS; ++i) joints[i] = source.p[i];
        root = joints[0];
        totalLength = 0;
        for (int i = 0; i < JOINTS; ++i) {
            lengths[i] = std::max(0.001f, len(joints[i + 1] - joints[i]));
            totalLength += lengths[i];
        }
        target = joints[JOINTS];
        initialized = true;
    }

    // Solve a flexible chain toward an arbitrary 2D target using FABRIK.
    // Unreachable targets extend naturally; reachable targets retain each
    // segment length. A small pole bias prevents perfectly straight,
    // palm-tree-like poses and preserves an organic preferred bend.
    void solve(V2 newRoot, V2 newTarget, V2 preferredBend = V2(0, 1)) {
        if (!initialized) return;
        root = newRoot;
        target = newTarget;
        bendPole = norm(preferredBend);
        if (len(bendPole) < 0.001f) bendPole = V2(0, 1);

        const V2 toTarget = target - root;
        const float distance = len(toTarget);
        const V2 axis = distance > 0.001f ? toTarget * (1.f / distance) : V2(1, 0);

        if (distance >= totalLength) {
            joints[0] = root;
            for (int i = 0; i < JOINTS; ++i)
                joints[i + 1] = joints[i] + axis * lengths[i];
            return;
        }

        const V2 fixedRoot = root;
        for (int pass = 0; pass < std::max(1, iterations); ++pass) {
            joints[JOINTS] = target;
            for (int i = JOINTS - 1; i >= 0; --i) {
                V2 d = norm(joints[i] - joints[i + 1]);
                if (len(d) < 0.001f) d = axis * -1.f;
                joints[i] = joints[i + 1] + d * lengths[i];
            }
            joints[0] = fixedRoot;
            for (int i = 0; i < JOINTS; ++i) {
                V2 d = norm(joints[i + 1] - joints[i]);
                if (len(d) < 0.001f) d = axis;
                joints[i + 1] = joints[i] + d * lengths[i];
            }
            // Gentle organic curvature; never changes the segment lengths
            // permanently because the next FABRIK pass re-enforces them.
            if (bend > 0 && JOINTS > 2) {
                for (int i = 1; i < JOINTS; ++i) {
                    const float w = std::sin(3.14159265f * (float)i / JOINTS) * bend;
                    joints[i] += bendPole * (w * 0.35f);
                }
            }
        }
        // Final backward/forward constraint pass to restore exact lengths.
        joints[JOINTS] = target;
        for (int i = JOINTS - 1; i >= 0; --i) {
            V2 d = norm(joints[i] - joints[i + 1]);
            if (len(d) < 0.001f) d = axis * -1.f;
            joints[i] = joints[i + 1] + d * lengths[i];
        }
        joints[0] = fixedRoot;
        for (int i = 0; i < JOINTS; ++i) {
            V2 d = norm(joints[i + 1] - joints[i]);
            if (len(d) < 0.001f) d = axis;
            joints[i + 1] = joints[i] + d * lengths[i];
        }
    }

    float maxLengthError() const {
        float e = 0;
        for (int i = 0; i < JOINTS; ++i)
            e = std::max(e, std::fabs(len(joints[i + 1] - joints[i]) - lengths[i]));
        return e;
    }
};

} // namespace bm
