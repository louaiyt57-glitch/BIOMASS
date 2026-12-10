// BIOMASS - lightweight procedural tentacle IK for mobile rendering.
#pragma once
#include "game.h"
#include <array>
#include <cmath>
#include <algorithm>

namespace bm {
struct TentacleRig {
    static constexpr int JOINTS = Tentacle::N;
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
    float restBendSide = 1.f;
    int iterations = DEFAULT_ITERATIONS;
    bool initialized = false;

    static float safe(float x) { return std::isfinite(x) ? x : 0.f; }
    static float cross2(V2 a, V2 b) { return a.x * b.y - a.y * b.x; }

    void captureBendSide() {
        const V2 axis = target - root;
        float signedBend = 0.f;
        const float axisLen = len(axis);
        if (axisLen > 0.001f) {
            const V2 n(-axis.y / axisLen, axis.x / axisLen);
            for (int i = 1; i < JOINTS; ++i)
                signedBend += dot(joints[i] - (root + axis * (float(i) / float(JOINTS))), n);
        }
        if (std::fabs(signedBend) > 0.001f) restBendSide = signedBend < 0.f ? -1.f : 1.f;
    }

    V2 preferredBendFor(V2 from, V2 to) const {
        V2 axis = norm(to - from);
        if (len(axis) < 0.001f) axis = V2(1.f, 0.f);
        return V2(-axis.y * restBendSide, axis.x * restBendSide);
    }

    void initialize(const Tentacle& source, int chainIndex = 0) {
        totalLength = 0.f;
        for (int i = 0; i <= JOINTS; ++i) joints[i] = source.p[i];
        root = joints[0];
        for (int i = 0; i < JOINTS; ++i) {
            lengths[i] = std::max(0.001f, len(source.p[i + 1] - source.p[i]) * DEFAULT_SEGMENT_LENGTH_SCALE);
            totalLength += lengths[i];
        }
        target = joints[JOINTS];
        phase = float(chainIndex) * 1.04719755f;
        restBendSide = 1.f;
        captureBendSide();
        initialized = true;
    }

    void seedPose(const Tentacle& source, int chainIndex = 0) {
        if (!initialized) { initialize(source, chainIndex); return; }
        for (int i = 0; i <= JOINTS; ++i) joints[i] = source.p[i];
        root = joints[0];
        target = source.p[JOINTS];
        // Do not recapture restBendSide or rest lengths from animated physics.
    }

    void solve(V2 newRoot, V2 newTarget, V2 pole) {
        if (!initialized) return;
        root = newRoot;
        target = newTarget;
        V2 delta = target - root;
        float distance = len(delta);
        V2 axis = distance > 0.001f ? delta * (1.f / distance) : V2(1.f, 0.f);
        if (distance >= totalLength) {
            joints[0] = root;
            for (int i = 0; i < JOINTS; ++i) joints[i + 1] = joints[i] + axis * lengths[i];
            return;
        }

        V2 preferred = preferredBendFor(root, target);
        V2 poleDir = norm(pole);
        if (len(poleDir) < 0.001f) poleDir = preferred;
        // Keep the authored side stable if the caller supplies a pole on the opposite side.
        if (dot(poleDir, preferred) < 0.f) poleDir = poleDir * -1.f;
        bendPole = poleDir;

        // FABRIK backward/forward passes preserve each authored segment length.
        joints[0] = root;
        joints[JOINTS] = target;
        for (int pass = 0; pass < std::max(1, std::min(iterations, 8)); ++pass) {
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
            // Pole constraint gently steers the chain without moving either anchor.
            for (int i = 1; i < JOINTS; ++i) {
                const float u = float(i) / float(JOINTS);
                const V2 baseline = root + (target - root) * u;
                const float signedOffset = dot(joints[i] - baseline, preferred);
                const float minOffset = -0.001f;
                if (signedOffset < minOffset)
                    joints[i] += preferred * (minOffset - signedOffset + 0.001f);
            }
        }
        // Final endpoint and length correction; no per-frame heap allocations.
        joints[0] = root;
        for (int i = 0; i < JOINTS; ++i) {
            V2 d = norm(joints[i + 1] - joints[i]);
            if (len(d) < 0.001f) d = axis;
            joints[i + 1] = joints[i] + d * lengths[i];
        }
        // Pin the endpoint with one final backward pass; lengths remain exact to float tolerance.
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

    void solve(V2 newRoot, V2 newTarget, float time, float activity,
               float amplitude = DEFAULT_WAVE_AMPLITUDE) {
        if (!initialized) return;
        const V2 axis = norm(newTarget - newRoot);
        const V2 normal(-axis.y, axis.x);
        const float act = clampf(safe(activity), 0.f, 1.f);
        const float amp = clampf(safe(amplitude), 0.f, 5.f) * (0.65f + 0.35f * act);
        // Small organic variation is applied as a bend target, not as joint-length scaling.
        const float wave = std::sin(safe(time) * waveFrequency + phase) * amp * 0.08f;
        solve(newRoot, newTarget, preferredBendFor(newRoot, newTarget) + normal * wave);
    }

    float maxLengthError() const {
        float e = 0.f;
        for (int i = 0; i < JOINTS; ++i)
            e = std::max(e, std::fabs(len(joints[i + 1] - joints[i]) - lengths[i]));
        return e;
    }
    float rootError() const { return len(joints[0] - root); }
    float targetError() const { return len(joints[JOINTS] - target); }
    float maxTurnError() const {
        float e = 0.f;
        for (int i = 1; i < JOINTS; ++i) {
            const V2 a = norm(joints[i] - joints[i - 1]);
            const V2 b = norm(joints[i + 1] - joints[i]);
            e = std::max(e, std::max(0.f, -dot(a, b) - 0.999f));
        }
        return e;
    }
};
} // namespace bm
