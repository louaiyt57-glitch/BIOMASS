// BIOMASS - layered player character rig foundation (renderer-independent).
// All authored layers share stable joints; equipment layers inherit their host transform.
#pragma once
#include "game.h"
#include <array>
#include <cmath>

namespace bm {

enum PlayerJoint : uint8_t {
    PJ_ROOT, PJ_TORSO, PJ_HEAD, PJ_LEFT_SHOULDER, PJ_RIGHT_SHOULDER,
    PJ_LEFT_HAND, PJ_RIGHT_HAND, PJ_LEFT_HIP, PJ_RIGHT_HIP,
    PJ_LEFT_FOOT, PJ_RIGHT_FOOT, PJ_COUNT
};

enum PlayerLayerSlot : uint8_t {
    PL_BACK_TENTACLES, PL_BACK_LEG, PL_BODY, PL_HEAD, PL_EYE,
    PL_FRONT_LEG, PL_BACK_ARM, PL_FRONT_ARM, PL_CLOTHING_BODY,
    PL_CLOTHING_HEAD, PL_CLOTHING_BACK_ARM, PL_CLOTHING_FRONT_ARM,
    PL_COUNT
};

struct PlayerTransform {
    V2 position{};
    V2 pivot{}; // Authored pivot in this layer's own source-pixel coordinates.
    float rotation = 0.f;
    float scaleX = 1.f, scaleY = 1.f;
};

struct PlayerLayerBinding {
    PlayerLayerSlot slot = PL_BODY;
    PlayerJoint joint = PJ_TORSO;
    int drawOrder = 0;
    V2 localOffset{};
    V2 pivot{};
    bool equipment = false;
    PlayerLayerSlot follows = PL_BODY;
};

struct PlayerRigPose {
    std::array<V2, PJ_COUNT> joints{};
    std::array<float, PJ_COUNT> angles{};
    V2 footAnchor{};
    float torsoBob = 0.f;
    float torsoLean = 0.f;
    float facing = 1.f;
};

struct PlayerLayerRig {
    // Dimensions are authored in logical sprite pixels; render scale is applied later.
    float torsoHalfWidth = 8.f;
    float torsoHeight = 13.f;
    float headRadius = 5.f;
    float upperArm = 7.f, lowerArm = 6.f;
    float upperLeg = 6.f, lowerLeg = 6.f;
    float footDrop = 1.f;

    PlayerRigPose evaluate(V2 footAnchor, float facing, float gaitPhase,
                           float moveAmount, bool grounded, bool attacking,
                           float jumpBlend = 0.f) const {
        PlayerRigPose out;
        out.footAnchor = footAnchor;
        out.facing = facing < 0.f ? -1.f : 1.f;
        const float move = clampf(moveAmount, 0.f, 1.f);
        const float air = clampf(jumpBlend, 0.f, 1.f);
        const float swing = std::sin(gaitPhase) * move * (grounded ? 1.f : 0.18f);
        const float lift = grounded ? 0.f : air * 2.2f;
        const float rootY = footAnchor.y - footDrop;
        const V2 root(footAnchor.x, rootY);
        out.joints[PJ_ROOT] = root;
        out.joints[PJ_TORSO] = root + V2(0.f, -torsoHeight * 0.56f - lift);
        out.torsoBob = grounded ? std::fabs(std::sin(gaitPhase * 2.f)) * move * 0.65f : -lift * 0.25f;
        out.torsoLean = (attacking ? out.facing * 0.10f : 0.f) + swing * 0.035f;
        out.joints[PJ_TORSO].y -= out.torsoBob;

        const V2 torso = out.joints[PJ_TORSO];
        out.joints[PJ_HEAD] = torso + V2(0.f, -torsoHeight * 0.5f - headRadius * 0.55f);
        out.joints[PJ_LEFT_SHOULDER] = torso + V2(-torsoHalfWidth * 0.72f, -torsoHeight * 0.20f);
        out.joints[PJ_RIGHT_SHOULDER] = torso + V2(torsoHalfWidth * 0.72f, -torsoHeight * 0.20f);
        out.joints[PJ_LEFT_HIP] = root + V2(-torsoHalfWidth * 0.42f, -torsoHeight * 0.12f);
        out.joints[PJ_RIGHT_HIP] = root + V2(torsoHalfWidth * 0.42f, -torsoHeight * 0.12f);

        const float armSwing = swing * 0.72f;
        out.angles[PJ_LEFT_SHOULDER] = -armSwing + (attacking ? -0.65f : 0.f);
        out.angles[PJ_RIGHT_SHOULDER] = armSwing + (attacking ? -0.95f : 0.f);
        out.angles[PJ_LEFT_HIP] = swing;
        out.angles[PJ_RIGHT_HIP] = -swing;
        out.angles[PJ_HEAD] = -out.torsoLean * 0.35f;

        auto endpoint = [](V2 origin, float angle, float length) {
            return origin + V2(std::sin(angle) * length, std::cos(angle) * length);
        };
        out.joints[PJ_LEFT_HAND] = endpoint(out.joints[PJ_LEFT_SHOULDER], out.angles[PJ_LEFT_SHOULDER], upperArm + lowerArm);
        out.joints[PJ_RIGHT_HAND] = endpoint(out.joints[PJ_RIGHT_SHOULDER], out.angles[PJ_RIGHT_SHOULDER], upperArm + lowerArm);
        out.joints[PJ_LEFT_FOOT] = endpoint(out.joints[PJ_LEFT_HIP], out.angles[PJ_LEFT_HIP], upperLeg + lowerLeg);
        out.joints[PJ_RIGHT_FOOT] = endpoint(out.joints[PJ_RIGHT_HIP], out.angles[PJ_RIGHT_HIP], upperLeg + lowerLeg);
        // Grounded feet remain on the same authored baseline; gait only offsets their X.
        if (grounded) {
            out.joints[PJ_LEFT_FOOT].y = footAnchor.y;
            out.joints[PJ_RIGHT_FOOT].y = footAnchor.y;
            out.joints[PJ_LEFT_FOOT].x += std::max(0.f, swing) * 1.5f;
            out.joints[PJ_RIGHT_FOOT].x += std::max(0.f, -swing) * 1.5f;
        }
        return out;
    }

    PlayerTransform transformFor(const PlayerRigPose& pose,
                                 const PlayerLayerBinding& layer) const {
        const size_t joint = static_cast<size_t>(layer.joint);
        PlayerTransform t;
        t.position = pose.joints[joint] + V2(layer.localOffset.x * pose.facing,
                                             layer.localOffset.y);
        t.pivot = layer.pivot;
        t.rotation = pose.angles[joint] * pose.facing;
        t.scaleX = pose.facing;
        t.scaleY = 1.f;
        return t;
    }

    // Equipment shares its host's joint and offset, but retains its own image pivot.
    PlayerTransform equipmentTransform(const PlayerRigPose& pose,
                                       const PlayerLayerBinding& equipmentLayer,
                                       const PlayerLayerBinding& hostLayer) const {
        PlayerLayerBinding attached = equipmentLayer;
        attached.joint = hostLayer.joint;
        attached.localOffset += hostLayer.localOffset;
        return transformFor(pose, attached);
    }
};

} // namespace bm
