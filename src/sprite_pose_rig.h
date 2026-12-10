// BIOMASS - conservative pose limits for the existing cut-out sprite skeleton.
// The source sprites remain unchanged; angles map to torso, rear/front arms, rear/front legs.
#pragma once
#include "game.h"
#include <algorithm>
#include <cmath>

namespace bm {
struct SpritePoseLimits {
    float min[5];
    float max[5];
};

inline SpritePoseLimits spritePoseLimits(Kind kind) {
    // Limits are deliberately generous: they prevent broken flips while retaining
    // the authored silhouette and the existing attack/locomotion poses.
    switch (kind) {
    case HUMAN:      return {{-0.45f, -1.35f, -1.35f, -1.05f, -1.05f},
                             { 0.45f,  1.85f,  1.85f,  1.05f,  1.05f}};
    case SOLDIER:    return {{-0.40f, -1.20f, -1.20f, -0.95f, -0.95f},
                             { 0.40f,  1.65f,  1.65f,  0.95f,  0.95f}};
    case HEAVY:      return {{-0.35f, -1.10f, -1.10f, -0.85f, -0.85f},
                             { 0.35f,  1.55f,  1.55f,  0.85f,  0.85f}};
    case DRONE:      return {{-0.65f, -1.65f, -1.65f, -0.45f, -0.45f},
                             { 0.65f,  1.65f,  1.65f,  0.45f,  0.45f}};
    case SPIDER:     return {{-0.55f, -1.80f, -1.80f, -1.55f, -1.55f},
                             { 0.55f,  1.80f,  1.80f,  1.55f,  1.55f}};
    case EXPERIMENT: return {{-0.75f, -1.75f, -1.75f, -1.35f, -1.35f},
                             { 0.75f,  2.10f,  2.10f,  1.35f,  1.35f}};
    case EYE:        return {{-0.45f, -1.60f, -1.60f, -0.60f, -0.60f},
                             { 0.45f,  1.60f,  1.60f,  0.60f,  0.60f}};
    case MUTANT:  return {{-0.65f, -1.35f, -1.35f, -1.20f, -1.20f},
                         { 0.65f,  2.75f,  2.75f,  1.35f,  1.35f}};
    case CONTAIN: return {{-0.45f, -1.70f, -1.70f, -1.25f, -1.25f},
                         { 0.45f,  2.35f,  2.35f,  1.35f,  1.35f}};
    case ELITE:   return {{-0.55f, -1.25f, -1.25f, -1.30f, -1.30f},
                         { 0.55f,  2.55f,  2.55f,  1.30f,  1.30f}};
    default:      return {{-3.14159f, -3.14159f, -3.14159f, -3.14159f, -3.14159f},
                         { 3.14159f,  3.14159f,  3.14159f,  3.14159f,  3.14159f}};
    }
}

inline void constrainSpritePose(Kind kind, float angles[5]) {
    const SpritePoseLimits limits = spritePoseLimits(kind);
    for (int i = 0; i < 5; ++i)
        angles[i] = std::max(limits.min[i], std::min(limits.max[i], angles[i]));
}
} // namespace bm

namespace bm {
// Stable interpolation for animated cut-out joints. Alpha is time-normalized by
// the caller; invalid values are ignored to prevent a bad frame poisoning a pose.
inline float blendPoseAngle(float current, float target, float alpha) {
    if (!std::isfinite(current)) current = 0.f;
    if (!std::isfinite(target)) target = current;
    if (!std::isfinite(alpha)) alpha = 1.f;
    alpha = std::max(0.f, std::min(1.f, alpha));
    return current + (target - current) * alpha;
}
inline void blendSpritePose(float current[5], const float target[5], float alpha) {
    for (int i = 0; i < 5; ++i)
        current[i] = blendPoseAngle(current[i], target[i], alpha);
}
} // namespace bm
