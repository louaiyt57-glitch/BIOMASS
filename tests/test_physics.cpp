// اختبار فيزياء بدون نافذة: g++ -O2 -std=c++17 -I../src test_physics.cpp && ./a.out
#include "game.h"
#include "arena.h"
#include <cstdio>
using namespace bm;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " #c " -> "); printf(__VA_ARGS__); printf("\n"); } else printf("ok: " #c "\n"); } while (0)
static void run(World& w, float sec, Input in) { for (int i = 0; i < (int)(sec * 60); i++) { w.update(1 / 60.f, in); in.jump = in.grab = in.eat = in.ab1 = in.ab2 = in.ab3 = false; } }
int main() {
    World w; w.init(); arena(w);
    Input idle;
    run(w, 3, idle);
    CHECK(w.pos.y > 120 && w.pos.y < 175, "y=%.1f", w.pos.y);          // لا يخترق الأرض
    CHECK(w.pinsCount >= 1, "pins=%d", w.pinsCount);
    float x0 = w.pos.x; Input right; right.ax = 1;
    run(w, 3, right);
    CHECK(w.pos.x - x0 > 100, "walked %.1f", w.pos.x - x0);
    CHECK(w.pos.y < 245, "y=%.1f", w.pos.y);
    Input jmp; jmp.jump = true; float yb = w.pos.y; float ymin = yb;
    for (int i = 0; i < 40; i++) { w.update(1/60.f, jmp); jmp.jump = false; ymin = std::min(ymin, w.pos.y); }
    CHECK(yb - ymin > 20, "jump h=%.1f", yb - ymin);
    // حمل ورمي وأكل: ضع عالماً بجانب الوحش
    World v; v.init(); arena(v); v.bodies.clear(); run(v, 2, idle);
    v.spawn(HUMAN, v.pos.x + 30, 160.f); v.spawn(HUMAN, v.pos.x - 30, 160.f);
    Input g; g.grab = true; v.update(1/60.f, g);
    CHECK(v.held >= 0, "held=%d", v.held);
    run(v, 0.5f, idle);
    Body& hb = v.bodies[v.held];
    CHECK(len(hb.pos - v.pos) < 40, "held dist %.1f", len(hb.pos - v.pos));
    Input th; th.grab = true; th.ax = 1; v.update(1/60.f, th);
    CHECK(v.held < 0, "thrown");
    float mx = 0; for (int i = 0; i < 60; i++) { v.update(1/60.f, idle); for (auto& b : v.bodies) mx = std::max(mx, std::fabs(b.vel.x)); }
    CHECK(mx > 150, "throw speed %.1f", mx);
    int n0 = v.eaten;
    for (int k = 0; k < 3; k++) {
        v.spawn(HUMAN, v.pos.x + 20, 160.f); v.throwLock = 0;
        Input a; a.grab = true; v.update(1/60.f, a); run(v, 0.3f, idle);
        if (v.held >= 0) { Input e; e.eat = true; v.update(1/60.f, e); }
        run(v, 0.2f, idle);
    }
    CHECK(v.eaten - n0 >= 3 && v.level == 2, "eaten=%d level=%d reach=%.0f", v.eaten, v.level, v.reach);
    float cd = v.cdDash; Input d; d.ab1 = true; d.ax = 1; v.update(1/60.f, d);
    CHECK(v.cdDash > cd && v.vel.x > 200, "dash vx=%.0f", v.vel.x);
    // التطور: 10 التهامات = المستوى 5 (الشكل 2)، 34 = المستوى 10 (الشكل 3)
    World ev; ev.init(); arena(ev); ev.bodies.clear(); CHECK(ev.nT == 6, "base form has six tentacles nT=%d", ev.nT); run(ev, 1, idle);
    for (int k = 0; k < 34; k++) {
        ev.spawn(HUMAN, ev.pos.x + 18, 160.f); ev.throwLock = 0;
        Input a; a.grab = true; ev.update(1/60.f, a); run(ev, 0.2f, idle);
        if (ev.held >= 0) { Input e2; e2.eat = true; ev.update(1/60.f, e2); }
        if (k == 9) CHECK(ev.level == 5 && ev.form() == 1 && ev.nT == 6, "lvl=%d form=%d nT=%d", ev.level, ev.form(), ev.nT);
        ev.hp = ev.maxHp;
    }
    CHECK(ev.level == 10 && ev.form() == 2 && ev.nT == 6, "lvl=%d form=%d nT=%d eaten=%d", ev.level, ev.form(), ev.nT, ev.eaten);
    run(ev, 2, idle); CHECK(ev.pos.y < 175 && std::isfinite(ev.pos.x), "evolved stable y=%.1f", ev.pos.y);
    // ===== تحكم يدوي بالمجسات =====
    {
        World m; m.init(); arena(m); m.bodies.clear(); run(m, 2, idle);
        // 1) الوصول: مجس 0 يتبع الإصبع
        Input a; a.aimOn = true; a.aimIdx = 0; a.aimX = m.pos.x + 40; a.aimY = m.pos.y - 40;
        run(m, 1.0f, a);
        V2 tip = m.t[0].p[Tentacle::N];
        CHECK(len(tip - V2(a.aimX, a.aimY)) < 12, "arm reach err=%.1f", len(tip - V2(a.aimX, a.aimY)));
        // 2) مجسات أخرى لا تتأثر (الأرجل ما زالت تسند)
        CHECK(m.pinsCount >= 1 && m.pos.y > 120, "legs still support pins=%d y=%.0f", m.pinsCount, m.pos.y);
        // 3) تثبيت بسطح: اسحب المجس لأرضية منصة فوقنا وتأكد أنه يتشبث
        World s; s.init(); arena(s); s.bodies.clear(); s.pos = V2(18 * 16.f, 9 * 16.f); s.vel = V2(); run(s, 1, idle);   // تحت المنصة (10..24, y=10)
        Input p2; p2.aimOn = true; p2.aimIdx = 0; float bestPin = 0;
        for (int i = 0; i < 90; i++) { p2.aimX = s.pos.x + 10; p2.aimY = 6 * 16.f + 8; s.update(1/60.f, p2); if (s.t[0].pinned) bestPin = 1; }
        CHECK(bestPin > 0 || s.t[0].pinned, "arm pinned to surface");
        // 4) إمساك تلقائي بطرف المجس ثم رمي نحو الإصبع
        World h; h.init(); arena(h); h.bodies.clear(); run(h, 2, idle);
        h.spawn(HUMAN, h.pos.x + 36, 160.f);
        Input q; q.aimOn = true; q.aimIdx = 0;
        for (int i = 0; i < 120 && h.held < 0; i++) { q.aimX = h.bodies[0].pos.x; q.aimY = h.bodies[0].pos.y; h.update(1/60.f, q); }
        CHECK(h.held >= 0 && h.heldArm == 0, "arm auto-grab held=%d arm=%d", h.held, h.heldArm);
        for (int i = 0; i < 40; i++) { q.aimX = h.pos.x + 30; q.aimY = h.pos.y - 40; h.update(1/60.f, q); }
        CHECK(h.held >= 0 && len(h.bodies[h.held].pos - V2(q.aimX, q.aimY)) < 25, "held follows finger d=%.1f", h.held >= 0 ? len(h.bodies[h.held].pos - V2(q.aimX, q.aimY)) : -1.f);
        Input th2 = q; th2.grab = true; th2.aimX = h.pos.x + 100; th2.aimY = h.pos.y - 5; h.update(1/60.f, th2);
        float mx = 0; for (int i = 0; i < 20; i++) { h.update(1/60.f, idle); for (auto& b : h.bodies) mx = std::max(mx, b.vel.x); }
        CHECK(h.held < 0 && mx > 150, "throw toward finger vx=%.0f", mx);
    }
    // برميل ينفجر ويكسر الجدار
    World e; e.init(); arena(e); e.bodies.clear();
    e.spawn(BARREL, 30 * 16.f, 43 * 16.f); e.pos = V2(45 * 16.f, 43 * 16.f - 30);
    e.bodies[0].vel = V2(-330, -60); e.bodies[0].st = B_THROWN;
    for (int i = 0; i < 180; i++) e.update(1/60.f, idle);
    CHECK(e.tiles[41][24] == AIR, "wall");
    printf("wall tile after barrel: %d (0=destroyed)\n", e.tiles[41][24]);
    // ===== الأعداء الجدد والطوابق =====
    {
        World w; w.init();
        int cnt[KIND_COUNT] = {0}, top[KIND_COUNT] = {0}, bot[KIND_COUNT] = {0};
        for (auto& b : w.bodies) { cnt[b.kind]++; if (b.pos.y < 21 * 16) top[b.kind]++; if (b.pos.y > 32 * 16) bot[b.kind]++; CHECK(!w.solidPx(b.pos), "spawn free kind=%d", (int)b.kind); }
        for (int k = 0; k < KIND_COUNT; k++) printf("  %-18s total=%2d upper=%2d lower=%2d\n", KIND_NAME[k], cnt[k], top[k], bot[k]);
        CHECK(cnt[MUTANT] == 1 && cnt[CONTAIN] == 1 && cnt[ELITE] == 1, "3 bosses placed");
        CHECK(top[MUTANT] + top[CONTAIN] + top[ELITE] == 0, "no bosses upstairs");
        CHECK(cnt[DRONE] > 0 && cnt[EYE] > 0 && cnt[SPIDER] > 0 && cnt[EXPERIMENT] > 0 && cnt[HEAVY] > 0, "all minor kinds exist");
        // الزعيم لا يُمسك قبل إنهاكه
        World g; g.init(); arena(g); g.bodies.clear(); g.spawn(MUTANT, g.pos.x + 30, 160.f);
        CHECK(!g.canGrab(g.bodies[0]), "boss locked at full hp");
        g.bodies[0].hp = g.bodies[0].maxHp * 0.25f;
        CHECK(g.canGrab(g.bodies[0]), "boss grabbable when weak");
        // الآلات لا تؤكل
        World r; r.init(); arena(r); r.bodies.clear(); r.spawn(DRONE, r.pos.x + 30, 120.f); r.spawn(HUMAN, r.pos.x - 30, 160.f);
        r.held = 0; r.heldArm = 0; r.bodies[0].st = B_HELD; Input ea; ea.eat = true; r.update(1/60.f, ea);
        CHECK(r.eaten == 0 && r.bodies[0].alive, "drone not edible");
        // الطائرة تحوم ولا تسقط
        World f; f.init(); arena(f); f.bodies.clear(); f.state = 1; f.spawn(DRONE, 600.f, 100.f); float y0 = f.bodies[0].pos.y; run(f, 3, idle);
        CHECK(std::fabs(f.bodies[0].pos.y - y0) < 40, "drone hovers dy=%.1f", f.bodies[0].pos.y - y0);
        // الجندي يطلق الرصاص ويؤذي
        World sd; sd.init(); arena(sd); sd.bodies.clear(); run(sd, 2, idle); sd.spawn(SOLDIER, sd.pos.x + 60, 160.f); float h0 = sd.hp; run(sd, 4, idle);
        CHECK(sd.hp < h0, "soldier hurts hp %.0f->%.0f", h0, sd.hp);
        // الاندفاع يؤذي العدو
        World dd; dd.init(); arena(dd); dd.bodies.clear(); run(dd, 2, idle); dd.setLevel(2); dd.spawn(HEAVY, dd.pos.x + 24, 160.f); float hh = dd.bodies[0].hp;
        Input da; da.ab1 = true; da.ax = 1; dd.update(1/60.f, da); da.ab1 = false; run(dd, 0.4f, da);
        CHECK(dd.bodies[0].hp < hh, "dash damages heavy");
        // باب الخروج
        World ex; ex.init(); arena(ex); ex.bodies.clear(); ex.pos = V2(6 * 16.f, 126 * 16.f); run(ex, 1, idle);
        CHECK(ex.state == 2, "exit wins state=%d", ex.state);
    }
    // ===== تقطيع الأجسام والضرب =====
    {
        // رمي عنيف على جدار ينفصل جزء على الأقل (عدة محاولات)
        int sep = 0, tr = 12;
        for (int k = 0; k < tr; k++) {
            World w; w.init(); arena(w); w.bodies.clear(); w.rng.s = 77u + k * 9973u; w.pos = V2(300, 100); w.state = 1;
            w.spawn(SOLDIER, 15 * 16.f - 40, 160.f); w.bodies[0].pos = V2(220.f, 110.f); w.bodies[0].vel = V2(-450, -20); w.bodies[0].st = B_THROWN;
            for (int i = 0; i < 90; i++) w.update(1/60.f, idle);
            if (w.bodies[0].lost) sep++;
        }
        CHECK(sep >= 3, "hard throws dismember %d/%d", sep, tr);
        // ضربة ضعيفة جداً لا تفصل شيئاً
        World w2; w2.init(); arena(w2); w2.bodies.clear(); w2.spawn(HUMAN, 500.f, 160.f); w2.damageBody(w2.bodies[0], 1.f, V2(1, 0), 50.f);
        CHECK(w2.bodies[0].lost == 0 && w2.limbs.empty(), "weak hit keeps parts");
        // قتل بقوة كبيرة يفصل
        World w3; w3.init(); arena(w3); w3.bodies.clear(); w3.spawn(HUMAN, 500.f, 160.f); w3.damageBody(w3.bodies[0], 100.f, V2(1, 0), 400.f);
        CHECK(w3.bodies[0].lost != 0 && !w3.limbs.empty() && w3.bodies[0].st == B_DEAD, "kill detaches lost=%d limbs=%zu", w3.bodies[0].lost, w3.limbs.size());
        // الأطراف تستقر على الأرض
        for (int i = 0; i < 180; i++) w3.update(1/60.f, idle);
        bool ok = true; for (auto& l : w3.limbs) if (w3.solidPx(l.p) || l.p.y > 200) ok = false;
        CHECK(ok, "limbs rest on floor");
        // فقدان الساقين يبطئ الحركة
        World w4; w4.init(); arena(w4); w4.bodies.clear(); w4.spawn(EXPERIMENT, 400.f, 160.f);
        float m0 = w4.mobility(w4.bodies[0]); w4.bodies[0].lost = P_LEG_B | P_LEG_F; float m1 = w4.mobility(w4.bodies[0]);
        CHECK(m1 < m0 * 0.3f, "legless slower");
        // فقدان الرأس = موت
        World w5; w5.init(); arena(w5); w5.bodies.clear(); w5.spawn(HUMAN, 400.f, 160.f); w5.detach(w5.bodies[0], V2(1, 0), 500.f, 5);
        CHECK(w5.bodies[0].st == B_DEAD || (w5.bodies[0].lost & P_HEAD) == 0, "head loss kills");
        // هجوم اللاعب
        World a; a.init(); arena(a); a.bodies.clear(); run(a, 2, idle); a.spawn(SOLDIER, a.pos.x + 22, 160.f); a.facing = 1; float hp0 = a.bodies[0].hp;
        Input at; at.atk = true; a.update(1/60.f, at); at.atk = false;
        CHECK(a.bodies[0].hp < hp0, "attack damages %.0f->%.0f", hp0, a.bodies[0].hp);
        float cd0 = a.cdAtk; a.update(1/60.f, at); CHECK(cd0 > 0, "attack cooldown");
    }
    // محاكاة طويلة: ثبات عددي
    World s; s.init(); Input rr; rr.ax = 1;
    for (int i = 0; i < 60 * 90; i++) { if (i % 50 == 0) rr.jump = true; s.update(1/60.f, rr); rr.jump = false; rr.grab = (i % 200 == 0); }
    CHECK(std::isfinite(s.pos.x) && std::isfinite(s.pos.y), "finite");
    printf("after 90s: x=%.0f hp=%.0f state=%d bodies=%zu\n", s.pos.x, s.hp, s.state, s.bodies.size());
    printf(fails ? "FAILED %d\n" : "ALL PASSED\n", fails);
    return fails != 0;
}
