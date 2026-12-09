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
    // Signed local bend preference captured from this tentacle's authored/physics rest pose.
    // Each of the six chains keeps its own side instead of following noisy frame-to-frame offsets.
    float restBendSide = 1.f;
    // Maximum change in direction between neighboring links (radians).
    // A generous limit keeps organic loops possible while rejecting needle-like kinks.
    float maxJointTurn = 2.20f;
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
        const V2 axis = norm(joints[JOINTS] - joints[0]);
        const V2 perpendicular(-axis.y, axis.x);
        const V2 chordMid = (joints[0] + joints[JOINTS]) * 0.5f;
        const V2 poseMid = joints[JOINTS / 2];
        const float signedOffset = dot(poseMid - chordMid, perpendicular);
        // A nearly straight initial chain gets a deterministic default side.
        restBendSide = std::fabs(signedOffset) > 0.01f ? (signedOffset > 0 ? 1.f : -1.f) : 1.f;
        initialized = true;
    }

    // Refresh the animated pose without recalculating the skeleton's rest lengths.
    // Existing Verlet motion seeds each frame while the rig keeps stable bone lengths.
    void seedPose(const Tentacle& source) {
        if (!initialized) { initialize(source); return; }
        for (int i = 0; i <= JOINTS; ++i) joints[i] = source.p[i];
        root = joints[0];
        target = joints[JOINTS];
    }

    V2 preferredBendFor(V2 newRoot, V2 newTarget) const {
        const V2 axis = norm(newTarget - newRoot);
        if (len(axis) < 0.001f) return V2(0, restBendSide);
        return V2(-axis.y * restBendSide, axis.x * restBendSide);
    }

    V2 constrainDirection(V2 previousDirection, V2 candidateDirection) const {
        previousDirection = norm(previousDirection);
        candidateDirection = norm(candidateDirection);
        if (len(previousDirection) < 0.001f) return candidateDirection;
        if (len(candidateDirection) < 0.001f) return previousDirection;
        const float cross = previousDirection.x * candidateDirection.y -
                            previousDirection.y * candidateDirection.x;
        const float cosine = clampf(dot(previousDirection, candidateDirection), -1.f, 1.f);
        const float angle = std::atan2(cross, cosine);
        const float limited = clampf(angle, -maxJointTurn, maxJointTurn);
        const float cs = std::cos(limited), sn = std::sin(limited);
        return V2(previousDirection.x * cs - previousDirection.y * sn,
                  previousDirection.x * sn + previousDirection.y * cs);
    }

    void solve(V2 newRoot, V2 newTarget, V2 preferredBend = V2(0, 1)) {
        if (!initialized) return;
        root = newRoot;
        target = newTarget;
        bendPole = norm(preferredBend);
        if (len(bendPole) < 0.001f) bendPole = V2(0, 1);

        const V2 delta = target - root;
        const float distance = len(delta);
        const V2 axis = distance > 0.001f ? delta * (1.f / distance) : V2(1, 0);

        // An unreachable target produces a fully extended chain with exact link lengths.
        if (distance >= totalLength) {
            joints[0] = root;
            for (int i = 0; i < JOINTS; ++i)
                joints[i + 1] = joints[i] + axis * lengths[i];
            return;
        }

        // First solve preserves the seeded pose while introducing the preferred bend.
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
                if (i > 0) d = constrainDirection(joints[i] - joints[i - 1], d);
                joints[i + 1] = joints[i] + d * lengths[i];
            }
            for (int i = 1; i < JOINTS; ++i) {
                const float w = std::sin(3.14159265f * float(i) / JOINTS);
                joints[i] += bendPole * (bend * w);
            }
        }

        // Settle without additional bend offsets. This converges both endpoint
        // constraints after the artistic bend bias, avoiding visible tip drift.
        const int settlePasses = std::max(32, std::max(1, iterations) * 8);
        for (int pass = 0; pass < settlePasses; ++pass) {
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
                if (i > 0) d = constrainDirection(joints[i] - joints[i - 1], d);
                joints[i + 1] = joints[i] + d * lengths[i];
            }
        }
    }

    float maxTurnError() const {
        float excess = 0.f;
        for (int i = 1; i < JOINTS; ++i) {
            const V2 a = norm(joints[i] - joints[i - 1]);
            const V2 b = norm(joints[i + 1] - joints[i]);
            if (len(a) < 0.001f || len(b) < 0.001f) continue;
            const float angle = std::fabs(std::atan2(a.x * b.y - a.y * b.x, dot(a, b)));
            excess = std::max(excess, angle - maxJointTurn);
        }
        return std::max(0.f, excess);
    }

    float maxLengthError() const {
        float e = 0;
        for (int i = 0; i < JOINTS; ++i)
            e = std::max(e, std::fabs(len(joints[i + 1] - joints[i]) - lengths[i]));
        return e;
    }

    float rootError() const { return len(joints[0] - root); }
    float targetError() const { return len(joints[JOINTS] - target); }
};
} // namespace bm
