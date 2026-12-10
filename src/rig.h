// BIOMASS - lightweight procedural tentacle IK for mobile rendering.
// Fixed-size storage only. Physics remains authoritative for gameplay contacts.
#pragma once
#include "game.h"
#include <array>
#include <cmath>
#include <algorithm>

namespace bm {
struct TentacleRig {
    static constexpr int JOINTS = Tentacle::N;
    // Mobile tuning: six chains x ten links, six FABRIK passes, no heap work.
    static constexpr int DEFAULT_ITERATIONS = 6;
    static constexpr float DEFAULT_SEGMENT_LENGTH_SCALE = 1.0f;
    static constexpr float DEFAULT_WAVE_AMPLITUDE = 1.8f;
    static constexpr float DEFAULT_WAVE_FREQUENCY = 2.2f;

    std::array<V2, JOINTS + 1> joints{};
    std::array<float, JOINTS> lengths{};
    V2 root{}, target{}, bendPole{0, 1};
    float totalLength = 0.f;
    float waveAmplitude = DEFAULT_WAVE_AMPLITUDE;
    float waveFrequency = DEFAULT_WAVE_FREQUENCY;
    float phase = 0.f;
    int iterations = DEFAULT_ITERATIONS;
    bool initialized = false;

    static float safe(float x) { return std::isfinite(x) ? x : 0.f; }

    void initialize(const Tentacle& source, int chainIndex = 0) {
        totalLength = 0.f;
        for (int i = 0; i <= JOINTS; ++i) joints[i] = source.p[i];
        root = joints[0];
        for (int i = 0; i < JOINTS; ++i) {
            lengths[i] = std::max(0.001f, len(source.p[i + 1] - source.p[i]) *
                                           DEFAULT_SEGMENT_LENGTH_SCALE);
            totalLength += lengths[i];
        }
        target = joints[JOINTS];
        phase = float(chainIndex) * 1.04719755f;
        initialized = true;
    }

    void seedPose(const Tentacle& source, int chainIndex = 0) {
        if (!initialized) { initialize(source, chainIndex); return; }
        // Keep authored rest lengths; use the physics chain only as a stable pose seed.
        for (int i = 0; i <= JOINTS; ++i) joints[i] = source.p[i];
        root = joints[0];
        target = source.p[JOINTS];
    }

    // Fixed-size FABRIK with an organic travelling wave. The wave is zero at
    // both endpoints, so the body attachment and tip target never drift.
    void solve(V2 newRoot, V2 newTarget, float time, float activity,
               float amplitude = DEFAULT_WAVE_AMPLITUDE) {
        if (!initialized) return;
        root = newRoot;
        target = newTarget;
        const V2 delta = target - root;
        const float distance = len(delta);
        const V2 axis = distance > 0.001f ? delta * (1.f / distance) : V2(1.f, 0.f);
        const V2 normal(-axis.y, axis.x);
        const float t = safe(time);
        const float act = clampf(safe(activity), 0.f, 1.f);
        const float amp = clampf(safe(amplitude), 0.f, 5.f) * (0.65f + 0.35f * act);

        if (distance >= totalLength) {
            joints[0] = root;
            for (int i = 0; i < JOINTS; ++i)
                joints[i + 1] = joints[i] + axis * lengths[i];
            return;
        }

        // Start from the previous rendered pose for temporal continuity.
        joints[0] = root;
        for (int i = 1; i < JOINTS; ++i) {
            const float u = float(i) / float(JOINTS);
            const float envelope = std::sin(3.14159265f * u);
            const float wave = std::sin(t * waveFrequency + phase - u * 5.4f) *
                               amp * envelope;
            const V2 physicsSeed = joints[i];
            joints[i] = physicsSeed + normal * wave;
        }
        joints[JOINTS] = target;

        const int passes = std::max(1, std::min(iterations, 8));
        for (int pass = 0; pass < passes; ++pass) {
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
    }

    float maxLengthError() const {
        float e = 0.f;
        for (int i = 0; i < JOINTS; ++i)
            e = std::max(e, std::fabs(len(joints[i + 1] - joints[i]) - lengths[i]));
        return e;
    }
    float rootError() const { return len(joints[0] - root); }
    float targetError() const { return len(joints[JOINTS] - target); }
};
} // namespace bm
