// BIOMASS - independent organic motion profiles for up to six gameplay tentacle chains.
#pragma once
#include "game.h"
#include <cmath>

namespace bm {

struct TentacleMotionInput {
    float time = 0.f;
    float moveSpeed = 0.f;
    bool grounded = true;
    bool attacking = false;
    bool airborne = false;
    bool dashing = false;
    bool enraged = false;
    bool impact = false;
    bool landing = false;
    bool pinned = false;
    bool held = false;
};

struct TentacleMotion {
    static float finiteOrZero(float value) {
        return std::isfinite(value) ? value : 0.f;
    }
    // Keep the authored curl direction; animate around it instead of flipping sides.
    static V2 bendDirection(V2 authoredDirection, int index,
                            const TentacleMotionInput& in) {
        static constexpr float phase[6] = {0.0f, 1.13f, 2.31f, 3.47f, 4.62f, 5.71f};
        static constexpr float frequency[6] = {1.00f, 1.17f, 0.91f, 1.09f, 0.96f, 1.23f};
        const int k = index < 0 ? 0 : (index > 5 ? 5 : index);
        const float time = finiteOrZero(in.time);
        const float speed = std::fabs(finiteOrZero(in.moveSpeed));
        // A corrupted physics anchor must not inject NaN into the render pose.
        V2 safeAuthored(finiteOrZero(authoredDirection.x),
                        finiteOrZero(authoredDirection.y));
        V2 base = norm(safeAuthored);
        if (!std::isfinite(base.x) || !std::isfinite(base.y) || len(base) < 0.001f)
            base = V2(0.f, 1.f);

        float activity = clampf(speed / 180.f, 0.f, 1.f);
        float amplitude = 0.075f + activity * (in.grounded ? 0.11f : 0.055f);
        if (in.airborne) amplitude += 0.045f;
        if (in.attacking) amplitude += 0.13f;
        if (in.dashing) amplitude += 0.17f;
        if (in.enraged) amplitude += 0.07f;
        if (in.impact) amplitude += 0.10f;
        if (in.landing) amplitude += 0.035f;
        if (in.pinned) amplitude *= 0.18f;
        if (in.held) amplitude *= 0.10f;
        amplitude = clampf(amplitude, 0.015f, 0.42f);

        const float p = time * frequency[k] + phase[k];
        const float wave = std::sin(p) * 0.72f + std::sin(p * 0.47f + phase[(k + 2) % 6]) * 0.28f;
        const float recoil = in.impact ? std::sin(p * 2.35f + phase[(k + 3) % 6]) * 0.12f : 0.f;
        const float settle = in.landing ? std::sin(p * 1.65f + phase[(k + 1) % 6]) * 0.045f : 0.f;
        const float angle = clampf(wave * amplitude + recoil + settle, -0.55f, 0.55f);
        const float c = std::cos(angle), s = std::sin(angle);
        return V2(base.x * c - base.y * s, base.x * s + base.y * c);
    }

    static float bendAmount(int index, const TentacleMotionInput& in) {
        static constexpr float offset[6] = {0.00f, 0.018f, -0.012f, 0.026f, -0.006f, 0.012f};
        const int k = index < 0 ? 0 : (index > 5 ? 5 : index);
        const float speed = std::fabs(finiteOrZero(in.moveSpeed));
        float amount = 0.085f + offset[k];
        amount += clampf(speed / 180.f, 0.f, 1.f) * 0.025f;
        if (in.attacking) amount += 0.035f;
        if (in.dashing) amount += 0.045f;
        if (in.enraged) amount += 0.02f;
        if (in.impact) amount += 0.035f;
        if (in.landing) amount += 0.015f;
        if (in.pinned || in.held) amount *= 0.55f;
        return clampf(amount, 0.035f, 0.20f);
    }
};

} // namespace bm
