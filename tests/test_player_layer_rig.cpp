#include "player_layer_rig.h"
#include <cassert>
#include <cmath>
#include <iostream>

static bool near(float a, float b, float e=0.001f) { return std::fabs(a-b) <= e; }

int main() {
    bm::PlayerLayerRig rig;
    const bm::V2 anchor(120.f, 90.f);
    const auto idle = rig.evaluate(anchor, 1.f, 0.f, 0.f, true, false);
    assert(near(idle.footAnchor.y, 90.f));
    assert(near(idle.joints[bm::PJ_LEFT_FOOT].y, 90.f));
    assert(near(idle.joints[bm::PJ_RIGHT_FOOT].y, 90.f));
    assert(idle.joints[bm::PJ_HEAD].y < idle.joints[bm::PJ_TORSO].y);

    // Moving and attacking poses keep feet grounded and all attachments joint-bound.
    for (int i=0; i<360; ++i) {
        const float phase = float(i) * 0.11f;
        const auto pose = rig.evaluate(anchor, 1.f, phase, 1.f, true, (i%7)==0);
        assert(near(pose.joints[bm::PJ_LEFT_FOOT].y, anchor.y));
        assert(near(pose.joints[bm::PJ_RIGHT_FOOT].y, anchor.y));
        bm::PlayerLayerBinding body{bm::PL_BODY,bm::PJ_TORSO,0,{},bm::V2(8.f,12.f),false,bm::PL_BODY};
        bm::PlayerLayerBinding coat{bm::PL_CLOTHING_BODY,bm::PJ_TORSO,4,{},bm::V2(5.f,9.f),true,bm::PL_BODY};
        const auto a=rig.transformFor(pose,body);
        const auto b=rig.equipmentTransform(pose,coat,body);
        assert(near(a.position.x,b.position.x) && near(a.position.y,b.position.y));
        assert(near(a.rotation,b.rotation));
        assert(near(a.pivot.x,8.f) && near(a.pivot.y,12.f));
        assert(near(b.pivot.x,5.f) && near(b.pivot.y,9.f));
    }

    // Mirroring changes horizontal scale, not anchor height or joint connectivity.
    const auto left = rig.evaluate(anchor,-1.f,1.2f,0.8f,true,false);
    const auto right = rig.evaluate(anchor,1.f,1.2f,0.8f,true,false);
    assert(near(left.footAnchor.y,right.footAnchor.y));
    bm::PlayerLayerBinding arm{bm::PL_FRONT_ARM,bm::PJ_RIGHT_SHOULDER,2,{},bm::V2(3.f,4.f),false,bm::PL_BODY};
    const auto leftArm = rig.transformFor(left,arm);
    const auto rightArm = rig.transformFor(right,arm);
    assert(leftArm.scaleX == -1.f);
    assert(rightArm.scaleX == 1.f);
    assert(near(leftArm.pivot.x,3.f) && near(leftArm.pivot.y,4.f));
    assert(near(rightArm.pivot.x,3.f) && near(rightArm.pivot.y,4.f));

    // Airborne pose does not mutate the world-space ground anchor.
    const auto air = rig.evaluate(anchor,1.f,2.f,0.5f,false,false,1.f);
    assert(near(air.footAnchor.y,anchor.y));
    assert(air.joints[bm::PJ_TORSO].y < idle.joints[bm::PJ_TORSO].y);

    std::cout << "player layered rig checks passed\n";
}
