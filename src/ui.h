// BIOMASS - تخطيط الواجهة وحساب الإدخال (بدون raylib، قابل للاختبار)
#pragma once
#include "game.h"
#include <cstdio>
#include <cstddef>

namespace bm {

// مساحة التصميم 480x270، والأزرار نفسها على الشاشة واللمس
struct Btn { float x, y, r; };
static const Btn JOY = {52, 222, 34};
static const Btn B_JUMP = {438, 230, 26}, B_GRAB = {380, 244, 19}, B_EAT = {426, 178, 17};
static const Btn B_AB[3] = {{392, 192, 14}, {362, 208, 14}, {334, 226, 14}};
static const Btn B_GEAR = {455, 22, 14};
static const Btn B_ATK = {459, 190, 15};
static const Btn B_FORM = {459, 146, 15};

inline bool inBtn(const Btn& b, float px, float py, float pad = 8) {
    float dx = px - b.x, dy = py - b.y;
    return dx * dx + dy * dy <= (b.r + pad) * (b.r + pad);
}

// ضغطات هذا الإطار لكل زر (لمس + لوحة مفاتيح + يد تحكم)
struct Buttons {
    bool jump = false, grab = false, eat = false, atk = false;
    bool ab[3] = {false, false, false};
    bool morph = false;
};
// يحوّل حالة الأزرار إلى حواف ضغط في Input ويحدّث السابق
inline void applyButtons(Input& in, const Buttons& now, Buttons& prev) {
    in.jump = now.jump && !prev.jump;
    in.grab = now.grab && !prev.grab;
    in.eat = now.eat && !prev.eat;
    in.atk = now.atk && !prev.atk;
    in.ab1 = now.ab[0] && !prev.ab[0];
    in.ab2 = now.ab[1] && !prev.ab[1];
    in.ab3 = now.ab[2] && !prev.ab[2];
    in.morph = now.morph && !prev.morph;
    prev = now;
}

// عصا: الخروج من المنطقة الميتة وتقصير الطول إلى 1
inline V2 stickAxis(float dx, float dy, float dead = 0.18f) {
    float m = std::sqrt(dx * dx + dy * dy);
    if (m < dead) return V2();
    if (m > 1.f) { dx /= m; dy /= m; }
    return V2(dx, dy);
}

// شرائط HUD: نسبة مقصوصة إلى بكسلات
inline int barFill(float v, float vmax, int width) {
    if (width <= 0 || !(vmax > 0.f) || !(v > 0.f)) return 0;
    float f = v / vmax;
    if (f > 1.f) f = 1.f;
    return (int)(width * f);
}

// زر الإيقاف: يعمل بحافة الزر أو بمفتاح P، ويُبقي الحالة بلا تغيير خارج ذلك
inline bool pauseToggle(bool paused, bool gearEdge, bool keyP) {
    if (!gearEdge && !keyP) return paused;
    return !paused;
}

// نصوص HUD (تُختبر كما تُرسم)
inline void hudLevelText(char* out, size_t n, const World& w) {
    std::snprintf(out, n, "Lv.%d", w.level);
}
inline void hudBestText(char* out, size_t n, const World& w) {
    std::snprintf(out, n, "BEST Lv.%d", w.save.bestLevel);
}
inline void hudDeathText(char* out, size_t n, const World& w) {
    std::snprintf(out, n, "BEST Lv.%d  BOSSES %d/3  TAP TO RETRY", w.save.bestLevel, w.save.bestBosses);
}
inline void hudWinText(char* out, size_t n, const World& w) {
    std::snprintf(out, n, "TIME %.1fs  BEST %.1fs  WINS %d", w.time, w.save.bestTime, w.save.wins);
}

}  // namespace bm
