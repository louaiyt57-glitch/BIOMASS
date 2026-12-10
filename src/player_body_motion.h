// BIOMASS - smoothed body motion for the original red creature sprite.
// This preserves the authored pixel silhouette; it animates the whole body only.
#pragma once
#include "game.h"
#include <cmath>

namespace bm {
struct PlayerBodyPose {
    float scaleX = 1.f;
    float scaleY = 1.f;
    float tilt = 0.f;
    float bob = 0.f;
};

class PlayerBodyMotion {
    float lastTime = -1.f;
    PlayerBodyPose pose{};
    bool seeded = false;

    static float safe(float v) { return std::isfinite(v) ? v : 0.f; }
    static float mix(float a, float b, float t) { return a + (b - a) * t; }
public:
    PlayerBodyPose update(float time, V2 velocity, bool grounded,
                          float stepPhase, float attackTime, V2 attackDirection,
                          float dashTime, float hurt, float landingSquash) {
        time = safe(time);
        velocity.x = safe(velocity.x); velocity.y = safe(velocity.y);
        stepPhase = safe(stepPhase); attackTime = safe(attackTime);
        attackDirection.x = safe(attackDirection.x); attackDirection.y = safe(attackDirection.y);
        dashTime = safe(dashTime); hurt = safe(hurt); landingSquash = safe(landingSquash);

        const float speed = clampf(std::fabs(velocity.x) / 180.f, 0.f, 1.f);
        const float gait = grounded ? std::sin(stepPhase * 3.14159265f) : 0.f;
        const float impact = clampf(hurt * 2.2f + landingSquash, 0.f, 1.f);
        const float attack = attackTime > 0.f ? clampf(attackTime / 0.2f, 0.f, 1.f) : 0.f;

        PlayerBodyPose target;
        const float breath = std::sin(time * 3.15f) * 0.022f;
        target.scaleX = 1.f - breath * 0.55f + landingSquash * 0.15f;
        target.scaleY = 1.f + breath - landingSquash * 0.19f;
        target.scaleX += dashTime > 0.f ? 0.20f : 0.f;
        target.scaleY -= dashTime > 0.f ? 0.13f : 0.f;
        target.scaleX += attack * std::fabs(attackDirection.x) * 0.055f;
        target.scaleY -= attack * std::fabs(attackDirection.x) * 0.025f;
        target.tilt = clampf(velocity.x * 0.00125f, -0.18f, 0.18f);
        target.tilt += clampf(velocity.y * 0.00028f, -0.07f, 0.07f);
        target.tilt += attack * attackDirection.y * 0.035f;
        target.tilt -= (velocity.x < 0.f ? -1.f : 1.f) * impact * 0.045f;
        target.bob = grounded ? -std::fabs(gait) * (1.0f + speed * 1.2f) :
                     clampf(-velocity.y * 0.004f, -1.5f, 1.5f);
        target.bob += std::sin(time * 2.4f) * 0.35f * (1.f - speed);

        if (!seeded || time < lastTime) {
            pose = target;
            seeded = true;
        } else {
            const float dt = clampf(time - lastTime, 0.f, 0.1f);
            const float blend = 1.f - std::exp(-dt * 15.f);
            pose.scaleX = mix(pose.scaleX, target.scaleX, blend);
            pose.scaleY = mix(pose.scaleY, target.scaleY, blend);
            pose.tilt = mix(pose.tilt, target.tilt, blend);
            pose.bob = mix(pose.bob, target.bob, blend);
        }
        lastTime = time;
        return pose;
    }
};
} // namespace bm
