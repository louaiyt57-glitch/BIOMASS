// BIOMASS - species-specific animation tuning for every character sprite.
#pragma once
#include "game.h"
#include <cmath>

namespace bm {
struct CharacterMotionProfile {
    float gaitFrequency;
    float legSwing;
    float armSwing;
    float idleFrequency;
    float idleSway;
    float hoverFrequency;
    float hoverAmplitude;
    float bodyBob;
    float hitRecoil;
    float attackWindup;
};

inline CharacterMotionProfile characterMotionProfile(Kind kind) {
    switch (kind) {
    case HUMAN:      return {8.0f, 0.62f, 0.48f, 1.8f, 0.055f, 0.f, 0.f, 0.35f, 0.75f, 0.55f};
    case SOLDIER:    return {9.2f, 0.68f, 0.30f, 2.1f, 0.035f, 0.f, 0.f, 0.25f, 0.90f, 0.70f};
    case HEAVY:      return {6.2f, 0.42f, 0.20f, 1.25f, 0.025f, 0.f, 0.f, 0.18f, 1.15f, 0.95f};
    case DRONE:      return {0.f, 0.f, 0.42f, 2.8f, 0.08f, 12.5f, 0.52f, 1.25f, 0.35f, 0.25f};
    case SPIDER:     return {13.5f, 0.48f, 0.12f, 3.4f, 0.10f, 0.f, 0.f, 0.22f, 0.65f, 0.40f};
    case EXPERIMENT: return {12.2f, 0.82f, 0.70f, 4.8f, 0.18f, 0.f, 0.f, 0.55f, 1.0f, 0.75f};
    case MUTANT:     return {8.4f, 0.82f, 0.88f, 2.0f, 0.10f, 0.f, 0.f, 0.75f, 1.25f, 1.05f};
    case EYE:        return {0.f, 0.f, 0.55f, 3.0f, 0.07f, 14.0f, 0.72f, 1.45f, 0.45f, 0.35f};
    case CONTAIN:    return {0.f, 0.f, 0.24f, 1.8f, 0.035f, 3.2f, 0.22f, 1.8f, 1.35f, 1.10f};
    case ELITE:      return {10.8f, 0.72f, 0.62f, 2.6f, 0.07f, 0.f, 0.f, 0.35f, 1.0f, 1.15f};
    case BARREL:     return {0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f};
    default:         return {8.f, 0.6f, 0.5f, 2.f, 0.05f, 0.f, 0.f, 0.3f, 0.7f, 0.5f};
    }
}

inline float characterMotionPhase(Kind kind, float time, float x) {
    const auto p = characterMotionProfile(kind);
    if (!std::isfinite(time)) time = 0.f;
    if (!std::isfinite(x)) x = 0.f;
    return time * p.gaitFrequency + x * 0.3f;
}
} // namespace bm
