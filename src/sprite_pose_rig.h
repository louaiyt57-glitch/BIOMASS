// BIOMASS - conservative pose limits for the existing cut-out sprite skeleton.
// The source sprites remain unchanged; angles map to torso, rear/front arms, rear/front legs.
#pragma once
#include "game.h"
#include <algorithm>

namespace bm {
struct SpritePoseLimits {
    float min[5];
    float max[5];
};

inline SpritePoseLimits spritePoseLimits(Kind kind) {
    // Limits are deliberately generous: they prevent broken flips while retaining
    // the authored silhouette and the existing attack/locomotion poses.
    switch (kind) {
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
