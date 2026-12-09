// BIOMASS - skeletal-style tentacle rig (C++17, renderer-independent).
// This solver preserves the existing character art; it only solves joint positions.
#pragma once
#include "game.h"
#include <array>
#include <cmath>

namespace bm {
struct TentacleRig {
    static constexpr int JOINTS = Tentacle::N;
    std::array<V2, JOINTS + 1> joints{};
    std::array<float, JOINTS> lengths{};
    V2 root{}, target{}, bendPole{0, 1};
    float totalLength = 0, bend = 0.12f;
    int iterations = 16;
    bool initialized = false;

    void initialize(const Tentacle& source) {
        totalLength = 0;
        for (int i = 0; i <= JOINTS; ++i) joints[i] = source.p[i];
        root = joints[0];
        for (int i = 0; i < JOINTS; ++i) {
            lengths[i] = std::max(0.001f, len(joints[i + 1] - joints[i]));
            totalLength += lengths[i];
        }
        target = joints[JOINTS];
        initialized = true;
    }

    // Refresh the animated pose without recalculating the skeleton's rest lengths.
    // This lets existing Verlet motion seed each frame while the rig keeps a
    // stable bone-length definition across frames.
    void seedPose(const Tentacle& source) {
        if (!initialized) { initialize(source); return; }
        for (int i = 0; i <= JOINTS; ++i) joints[i] = source.p[i];
        root = joints[0];
        target = joints[JOINTS];
    }

    void solve(V2 newRoot, V2 newTarget, V2 preferredBend = V2(0, 1)) {
        if (!initialized) return;
        root = newRoot; target = newTarget;
        bendPole = norm(preferredBend);
        if (len(bendPole) < 0.001f) bendPole = V2(0, 1);
        const V2 delta = target - root;
        const float distance = len(delta);
        const V2 axis = distance > 0.001f ? delta * (1.f / distance) : V2(1, 0);
        if (distance >= totalLength) {
            joints[0] = root;
            for (int i = 0; i < JOINTS; ++i) joints[i + 1] = joints[i] + axis * lengths[i];
            return;
        }
        for (int pass = 0; pass < std::max(1, iterations); ++pass) {
            joints[JOINTS] = target;
            for (int i = JOINTS - 1; i >= 0; --i) {
                V2 d = norm(joints[i] - joints[i + 1]);
                if (len(d) < 0.001f) d = axis * -1.f;
                joints[i] = joints[i + 1] + d * lengths[i];
            }
            joints[0] = root;
            for (int i = 0; i < JOINTS; ++i) {
                V2 d = norm(joints[i + 1] - joints[i]);
                if (len(d) < 0.001f) d = axis;
                joints[i + 1] = joints[i] + d * lengths[i];
            }
            // Bias internal joints toward an individual organic bend pole.
            for (int i = 1; i < JOINTS; ++i) {
                float w = std::sin(3.14159265f * float(i) / JOINTS);
                joints[i] += bendPole * (bend * w);
            }
        }
        // Restore exact link lengths and anchored root after the bend bias.
        joints[JOINTS] = target;
        for (int i = JOINTS - 1; i >= 0; --i) {
            V2 d = norm(joints[i] - joints[i + 1]);
            if (len(d) < 0.001f) d = axis * -1.f;
            joints[i] = joints[i + 1] + d * lengths[i];
        }
        joints[0] = root;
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
