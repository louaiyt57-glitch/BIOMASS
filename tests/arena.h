// ساحة اختبار فيزياء صغيرة (الخريطة القديمة ذات 4 طوابق) تحل محل خريطة v7 في اختبارات الفيزياء فقط
#pragma once
#include "game.h"
namespace bm {
static const int AFR[4] = {10, 21, 32, 43};
inline void arena(World& w) {
    std::memset(w.tiles, 0, sizeof(w.tiles));
    w.bodies.clear(); w.bullets.clear(); w.limbs.clear(); w.parts.clear();
    for (int x = 0; x < 170; x++) w.tiles[0][x] = 1;
    for (int y = 0; y < 45; y++) { w.tiles[y][0] = 1; w.tiles[y][169] = 1; }
    for (int f = 0; f < 4; f++) w.fill(0, AFR[f], 169, AFR[f] + 1, SOLID);
    const int gap[3] = {150, 10, 150};
    for (int f = 0; f < 3; f++) w.fill(gap[f], AFR[f], gap[f] + 8, AFR[f] + 1, AIR);
    const int plat[][4] = {{0, 14, 26, 4}, {0, 40, 52, 6}, {0, 64, 76, 4}, {0, 88, 104, 6}, {0, 112, 124, 4},
                           {1, 120, 134, 4}, {1, 96, 110, 6}, {1, 70, 84, 4}, {1, 44, 58, 6}, {1, 24, 34, 4}};
    for (auto& p : plat) w.fill(p[1], AFR[p[0]] - p[3], p[2], AFR[p[0]] - p[3], SOLID);
    w.fill(24, AFR[3] - 9, 25, AFR[3] - 1, BREAK);
    w.pos = V2(56.f, AFR[0] * 16.f - 30.f); w.vel = V2();
    for (auto& tt : w.t) for (int j = 0; j <= Tentacle::N; j++) tt.p[j] = tt.q[j] = w.pos;
}
}
