// اختبارات انحدار: جداول الأعداء، الزعماء، انتقالات الحالة، التحكم، HUD، الحفظ.
// g++ -O2 -std=c++17 -I../src test_regression.cpp -o tr && ./tr
#include "game.h"
#include "ui.h"
#include <cstdio>
#include <cstring>
#include <string>
using namespace bm;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " #c " -> "); printf(__VA_ARGS__); printf("\n"); } else printf("ok: " #c "\n"); } while (0)

static void run(World& w, float sec, Input in = Input()) {
    for (int i = 0; i < (int)(sec * 60); i++) {
        w.update(1 / 60.f, in);
        in.jump = in.grab = in.eat = in.atk = in.ab1 = in.ab2 = in.ab3 = false;
    }
}
static int countOnFloor(const World& w, Kind k, int floor) {
    int n = 0;
    for (const auto& b : w.bodies) if (b.kind == k && w.floorAt(b.pos.y) == floor) n++;
    return n;
}
static int countKind(const World& w, Kind k) {
    int n = 0;
    for (auto& b : w.bodies) if (b.kind == k) n++;
    return n;
}
static bool hasSfx(const World& w, Sfx s) {
    for (uint8_t v : w.sfxq) if (v == (uint8_t)s) return true;
    return false;
}
static Body* findKind(World& w, Kind k) {
    for (auto& b : w.bodies) if (b.kind == k && b.alive) return &b;
    return nullptr;
}

int main() {
    // ===== 1) قائمة الأعداء: 7 أعداء + 3 زعماء + براميل =====
    {
        World w; w.init();
        CHECK(KIND_COUNT == 11, "kinds=%d", (int)KIND_COUNT);
        const Kind enemies[] = {HUMAN, SOLDIER, HEAVY, DRONE, SPIDER, EXPERIMENT, EYE};
        const Kind bosses[] = {MUTANT, CONTAIN, ELITE};
        int nb = 0;
        for (Kind k : bosses) { if (info(k).boss) nb++; }
        CHECK(nb == 3, "bosses=%d", nb);
        int ne = 0;
        for (Kind k : enemies) if (!info(k).boss && info(k).edible >= 0) ne++;
        CHECK(ne == 7, "enemies=%d", ne);
        CHECK(!info(BARREL).boss, "barrel not boss");
        // كل نوع من العشرة موجود في المستوى
        int present = 0;
        for (Kind k : enemies) if (findKind(w, k)) present++;
        for (Kind k : bosses) if (findKind(w, k)) present++;
        CHECK(present == 10, "kinds present=%d", present);
        // ثلاثة زعماء بالضبط، وكل واحد مرة واحدة
        CHECK(countKind(w, MUTANT) == 1 && countKind(w, CONTAIN) == 1 && countKind(w, ELITE) == 1,
              "mutant=%d contain=%d elite=%d", countKind(w, MUTANT), countKind(w, CONTAIN), countKind(w, ELITE));
    }

    // ===== 2) جداول التوطين حسب الطوابق (بعد إصلاح التبديل) =====
    {
        World w; w.init();
        CHECK(countOnFloor(w, HEAVY, 1) >= 2, "floor2 heavies=%d", countOnFloor(w, HEAVY, 1));
        CHECK(countOnFloor(w, EYE, 1) == 0, "floor2 eyes=%d", countOnFloor(w, EYE, 1));
        CHECK(countOnFloor(w, EYE, 2) >= 1, "floor3 eyes=%d", countOnFloor(w, EYE, 2));
        CHECK(countOnFloor(w, HEAVY, 2) == 0, "floor3 heavies=%d", countOnFloor(w, HEAVY, 2));
        CHECK(countOnFloor(w, SPIDER, 1) >= 2, "floor2 spiders=%d", countOnFloor(w, SPIDER, 1));
        CHECK(countOnFloor(w, EXPERIMENT, 2) >= 2, "floor3 experiments=%d", countOnFloor(w, EXPERIMENT, 2));
        CHECK(countOnFloor(w, HUMAN, 0) >= 10, "floor1 humans=%d", countOnFloor(w, HUMAN, 0));
        CHECK(countOnFloor(w, MUTANT, 2) == 1, "mutant on floor3");
        CHECK(countOnFloor(w, CONTAIN, 3) == 1 && countOnFloor(w, ELITE, 3) == 1, "final floor bosses");
    }

    // ===== 3) الطوابق: أربعة، ولكل واحدة فتحة هبوط =====
    {
        World w; w.init();
        for (int f = 1; f < 4; f++) CHECK(FR[f] > FR[f - 1] && FR[f] < MAPH, "FR[%d]=%d", f, FR[f]);
        for (int f = 0; f < 3; f++) {
            int gaps = 0;
            for (int x = 1; x < MAPW - 1; x++) {
                bool solidBelow = w.tiles[FR[f]][x] == 1 || w.tiles[FR[f] + 1][x] == 1;
                if (!solidBelow) gaps++;
            }
            CHECK(gaps > 0, "floor%d gaps=%d", f, gaps);
        }
    }

    // ===== 4) الهبوط فعليًا من كل طابق إلى الذي تحته =====
    {
        for (int f = 0; f < 3; f++) {
            World w; w.init(); w.bodies.clear();
            int gx = -1;
            int bestW = 0;
            for (int x = 12; x < MAPW - 12; ) {
                bool open = w.tiles[FR[f]][x] == 0 && w.tiles[FR[f] + 1][x] == 0 && w.tiles[FR[f] + 2][x] == 0;
                if (!open) { x++; continue; }
                int st = x; while (x < MAPW - 12 && w.tiles[FR[f]][x] == 0 && w.tiles[FR[f] + 1][x] == 0) x++;
                int wd = x - st;
                if (wd > bestW) { bestW = wd; gx = st + wd / 2; }
            }
            CHECK(gx > 0 && bestW >= 3, "floor%d gap at %d width %d", f, gx, bestW);
            if (gx < 0) continue;
            w.pos = V2(gx * 16.f + 8, (FR[f] - 4) * 16.f); w.vel = V2();
            run(w, 4.f);
            CHECK(w.floorAt(w.pos.y) == f + 1, "fell floor%d -> y=%.1f floor=%d", f, w.pos.y, w.floorAt(w.pos.y));
            CHECK(std::isfinite(w.pos.x) && std::isfinite(w.pos.y), "finite after fall");
        }
    }

    // ===== 5) انتقالات الحالة: موت ثم إعادة، ثم فوز =====
    {
        World w; w.init(); w.bodies.clear();
        w.save = SaveData();
        run(w, 1.f);
        CHECK(w.state == 0, "start state 0");
        w.hp = 0;
        w.update(1 / 60.f, Input());
        CHECK(w.state == 1, "state=%d", w.state);
        CHECK(w.save.deaths == 1 && w.save.runs == 1, "deaths=%d runs=%d", w.save.deaths, w.save.runs);
        CHECK(w.runRecorded, "run recorded");
        for (int i = 0; i < 30; i++) w.update(1 / 60.f, Input());
        CHECK(w.save.deaths == 1 && w.save.runs == 1, "no double count");
        w.init();
        CHECK(w.state == 0 && w.runRecorded == false && w.time == 0, "reset state");
        CHECK(w.save.deaths == 1, "save kept across init");
        // فوز
        World v; v.init(); v.bodies.clear(); v.save = SaveData();
        v.pos = V2(EXIT_X - 2, FR[3] * 16.f - 20); v.vel = V2();
        v.update(1 / 60.f, Input());
        CHECK(v.state == 2, "win state=%d", v.state);
        CHECK(v.save.wins == 1 && v.save.bestTime > 0, "wins=%d best=%.2f", v.save.wins, v.save.bestTime);
        CHECK(v.save.bestFloor == 3, "bestFloor=%d", v.save.bestFloor);
        CHECK(hasSfx(v, SFX_WIN), "win sound queued");
    }

    // ===== 6) الزعماء: مراحل المتحوّل، هجوم الحاوية، رشاش النخبة، القتل =====
    {
        World w; w.init(); w.bodies.clear();
        Body* m = nullptr;
        w.pos = V2(60, FR[3] * 16.f - 20); w.vel = V2();
        float fy = FR[3] * 16.f;
        w.spawn(MUTANT, w.pos.x + 60, fy);
        w.spawn(CONTAIN, w.pos.x + 90, fy);
        w.spawn(ELITE, w.pos.x + 30, fy);
        m = findKind(w, MUTANT);
        CHECK(m != nullptr, "mutant spawned");
        if (m) {
            // المرحلة 0 → 1 عند انتهاء المؤقّت
            m->phase = 0; m->t1 = 0; m->t2 = 0;
            for (int i = 0; i < 5; i++) w.update(1 / 60.f, Input());
            CHECK(m->phase == 1, "phase=%d", m->phase);
            m->t2 = 0;
            for (int i = 0; i < 5; i++) w.update(1 / 60.f, Input());
            CHECK(m->phase == 2, "charge phase=%d", m->phase);
            // المرحلة 2 تضرب 1.5×
            World a; a.init(); a.bodies.clear();
            a.spawn(MUTANT, a.pos.x + 20, FR[3] * 16.f);
            Body* ma = findKind(a, MUTANT);
            if (ma) {
                a.pos = V2(60, FR[3] * 16.f - 20);
                ma->pos = a.pos + V2(ma->r + a.R - 4.f, 0); ma->vel = V2(); ma->stun = 0;
                ma->phase = 0; ma->hitCd = 0; a.hp = 100;
                a.update(1 / 60.f, Input());
                float d0 = 100 - a.hp;
                ma->pos = a.pos + V2(ma->r + a.R - 4.f, 0); ma->vel = V2(); ma->stun = 0;
                ma->phase = 2; ma->hitCd = 0; ma->t2 = 1.f; ma->dirx = 1; a.hp = 100;
                a.update(1 / 60.f, Input());
                float d2 = 100 - a.hp;
                CHECK(d0 > 0 && std::fabs(d2 - d0 * 1.5f) < 0.01f, "dmg phase0=%.2f phase2=%.2f", d0, d2);
            }
        }
        // الحاوية: تنتقل وتطلق 7 رصاصات
        Body* c = findKind(w, CONTAIN);
        CHECK(c != nullptr, "contain spawned");
        if (c) {
            c->t1 = 0; w.bullets.clear();
            int before = w.shotsFired;
            for (int i = 0; i < 24; i++) w.update(1 / 60.f, Input());
            CHECK(w.shotsFired - before == 7, "contain fired=%d", w.shotsFired - before);
        }
        // النخبة تطلق رشقة
        Body* e = findKind(w, ELITE);
        CHECK(e != nullptr, "elite spawned");
        if (e) {
            e->pos = V2(w.pos.x + 40, e->pos.y); e->shootT = 0; e->shots = 0; e->t2 = 0; w.bullets.clear();
            w.update(1 / 60.f, Input());
            CHECK(!w.bullets.empty(), "elite fired=%d", (int)w.bullets.size());
        }
        // قتل زعيم يزيد العدّاد ويُصدر صوتًا
        World k; k.init(); k.bodies.clear(); k.spawn(MUTANT, k.pos.x + 40, FR[k.floorAt(k.pos.y)] * 16.f);
        Body* km = findKind(k, MUTANT);
        if (km) {
            k.sfxq.clear();
            k.damageBody(*km, 9999.f);
            k.update(1 / 60.f, Input());
            CHECK(k.bossesDown >= 1, "bossesDown=%d", k.bossesDown);
            CHECK(hasSfx(k, SFX_BOSS_DOWN), "bossdown sound");
        }
    }

    // ===== 7) الأصوات على الأحداث =====
    {
        World w; w.init(); w.bodies.clear(); run(w, 1.f);
        w.sfxq.clear();
        Input j; j.jump = true; w.update(1 / 60.f, j);
        CHECK(hasSfx(w, SFX_JUMP), "jump sound");
        w.sfxq.clear(); w.explode(w.pos, 40, 200, 5);
        CHECK(hasSfx(w, SFX_EXPLODE), "explode sound");
        w.sfxq.clear(); w.setLevel(3);
        CHECK(hasSfx(w, SFX_LEVELUP), "levelup sound");
        w.sfxq.clear();
        Body* sb = findKind(w, SOLDIER); if (!sb) sb = &w.bodies[0];
        w.shoot(*sb, V2(1, 0), 100, 3);
        CHECK(hasSfx(w, SFX_SHOOT), "shoot sound");
        for (int i = 0; i < 100; i++) { w.emit(SFX_HIT); }
        CHECK(w.sfxq.size() <= 64, "queue capped=%d", (int)w.sfxq.size());
    }

    // ===== 8) الحفظ والتقدم =====
    {
        SaveData d;
        d.bestLevel = 7; d.bestEaten = 33; d.bestBosses = 2; d.bestFloor = 3; d.runs = 4; d.wins = 1; d.deaths = 3; d.bestTime = 214.5;
        SaveData e; CHECK(e.parse(d.toString()), "parse ok");
        CHECK(e.bestLevel == 7 && e.bestEaten == 33 && e.bestBosses == 2 && e.bestFloor == 3, "roundtrip values");
        CHECK(e.runs == 4 && e.wins == 1 && e.deaths == 3, "roundtrip counters");
        CHECK(std::fabs(e.bestTime - 214.5) < 0.01, "bestTime=%.2f", e.bestTime);
        SaveData c; c.parse("garbage\nbestLevel=99\nbestFloor=-4\nbestBosses=9\nbestTime=-3\n");
        CHECK(c.bestLevel == 10 && c.bestFloor == 0 && c.bestBosses == 3 && c.bestTime == 0, "clamped %d %d %d %.1f", c.bestLevel, c.bestFloor, c.bestBosses, c.bestTime);
        SaveData empty; CHECK(empty.parse(""), "empty parse");
        CHECK(empty.bestLevel == 1 && empty.runs == 0, "empty defaults");
        // الدمج يحفظ الأفضل فقط
        World w; w.init(); w.save = SaveData(); w.bodies.clear();
        w.level = 6; w.eaten = 20; w.bossesDown = 2; w.pos = V2(100, FR[2] * 16.f - 8);
        w.endRun(false);
        CHECK(w.save.bestLevel == 6 && w.save.bestEaten == 20 && w.save.bestBosses == 2 && w.save.bestFloor == 2, "merge best");
        CHECK(w.saveDirtyNow() && !w.saveDirtyNow(), "dirty cleared once");
        w.level = 2; w.eaten = 4; w.bossesDown = 0; w.pos = V2(100, FR[0] * 16.f - 8);
        w.endRun(false);
        CHECK(w.save.bestLevel == 6 && w.save.bestEaten == 20, "worse run does not lower best");
    }

    // ===== 9) التحكم: حواف الأزرار، اللمس، العصا =====
    {
        Input in; Buttons prev, now;
        now.jump = true;
        applyButtons(in, now, prev);
        CHECK(in.jump, "press edge fires");
        applyButtons(in, now, prev);
        CHECK(!in.jump, "held does not repeat");
        now.jump = false; applyButtons(in, now, prev);
        CHECK(!in.jump, "release no fire");
        now.jump = true; applyButtons(in, now, prev);
        CHECK(in.jump, "second press fires");
        // أزرار مستقلة
        Input i2; Buttons p2, n2; n2.eat = true; n2.ab[1] = true;
        applyButtons(i2, n2, p2);
        CHECK(i2.eat && i2.ab2 && !i2.jump && !i2.grab && !i2.ab1, "independent buttons");
        // اللمس: مركز الزر داخل، البعيد خارج
        CHECK(bm::inBtn(B_JUMP, B_JUMP.x, B_JUMP.y), "center hits");
        CHECK(!bm::inBtn(B_JUMP, B_JUMP.x + 200, B_JUMP.y), "far misses");
        CHECK(bm::inBtn(B_JUMP, B_JUMP.x + B_JUMP.r + 7, B_JUMP.y), "pad hits");
        CHECK(!bm::inBtn(B_JUMP, B_JUMP.x + B_JUMP.r + 9, B_JUMP.y), "pad edge");
        // أزرار داخل مساحة التصميم
        const Btn all[] = {JOY, B_JUMP, B_GRAB, B_EAT, B_AB[0], B_AB[1], B_AB[2], B_ATK, B_GEAR};
        bool inside = true;
        for (const Btn& b : all) if (b.x - b.r < 0 || b.x + b.r > 480 || b.y - b.r < 0 || b.y + b.r > 270) inside = false;
        CHECK(inside, "buttons on screen");
        // العصا: منطقة ميتة وتقصير
        V2 a1 = stickAxis(0.1f, 0.05f); CHECK(len(a1) < 0.001f, "deadzone");
        V2 a2 = stickAxis(3.f, 4.f); CHECK(std::fabs(len(a2) - 1.f) < 0.001f, "clamped len=%.2f", len(a2));
        V2 a3 = stickAxis(0.5f, 0); CHECK(std::fabs(a3.x - 0.5f) < 0.001f, "small stick kept");
    }

    // ===== 10) HUD =====
    {
        CHECK(barFill(50, 100, 40) == 20, "half bar");
        CHECK(barFill(0, 100, 40) == 0, "zero bar");
        CHECK(barFill(-5, 100, 40) == 0, "negative bar");
        CHECK(barFill(200, 100, 40) == 40, "clamped bar");
        CHECK(barFill(10, 0, 40) == 0, "bad max");
        CHECK(barFill(10, 100, 0) == 0, "zero width");
        World w; w.init();
        char b[128];
        hudLevelText(b, sizeof b, w); CHECK(std::strcmp(b, "Lv.1") == 0, "level text=%s", b);
        w.save.bestLevel = 8; hudBestText(b, sizeof b, w); CHECK(std::strcmp(b, "BEST Lv.8") == 0, "best text=%s", b);
        w.save.bestBosses = 2; hudDeathText(b, sizeof b, w);
        CHECK(std::strstr(b, "BOSSES 2/3") && std::strstr(b, "BEST Lv.8"), "death text=%s", b);
        w.time = 61.25; w.save.bestTime = 40.5; w.save.wins = 3; hudWinText(b, sizeof b, w);
        CHECK(std::strstr(b, "61.2") && std::strstr(b, "40.5") && std::strstr(b, "WINS 3"), "win text=%s", b);
    }

    // ===== 11) كل عدو يعمل: محاكاة 8 ثوانٍ لكل نوع بلا NaN ولا انزلاق داخل الجدار =====
    {
        const Kind kinds[] = {HUMAN, SOLDIER, HEAVY, DRONE, SPIDER, EXPERIMENT, MUTANT, EYE, CONTAIN, ELITE};
        for (Kind k : kinds) {
            World w; w.init(); w.bodies.clear();
            run(w, 0.5f);
            w.spawn(k, w.pos.x + 70, info(k).flying ? FR[w.floorAt(w.pos.y)] * 16.f - 60.f : FR[w.floorAt(w.pos.y)] * 16.f);
            bool ok = true;
            for (int i = 0; i < 480; i++) {
                w.update(1 / 60.f, Input());
                for (auto& b : w.bodies) {
                    if (!b.alive) continue;
                    if (!std::isfinite(b.pos.x) || !std::isfinite(b.pos.y)) ok = false;
                }
                if (!std::isfinite(w.pos.x) || !std::isfinite(w.pos.y)) ok = false;
            }
            Body* bb = findKind(w, k);
            CHECK(ok && bb != nullptr, "%s survived 8s", KIND_NAME[k]);
            if (bb) CHECK(std::fabs(bb->pos.x) < MAPW * 16.f && bb->pos.y > 0 && bb->pos.y < MAPH * 16.f,
                          "%s in bounds (%.0f,%.0f)", KIND_NAME[k], bb->pos.x, bb->pos.y);
        }
    }

    // ===== 12) حواف إضافية: إيقاف، إعادة بعد الفوز، حدود الطوابق، الزعماء، الحفظ =====
    {
        // الإيقاف: لا يتغيّر بلا ضغطة، وينقلب مرة واحدة لكل حافة
        bool p = false;
        p = bm::pauseToggle(p, false, false); CHECK(!p, "idle pause stays off");
        p = bm::pauseToggle(p, true, false);  CHECK(p, "gear edge pauses");
        p = bm::pauseToggle(p, false, false); CHECK(p, "held gear keeps paused");
        p = bm::pauseToggle(p, false, true);  CHECK(!p, "P resumes");
        p = bm::pauseToggle(p, true, true);   CHECK(p, "both edges toggle once");

        // الموت عند hp=0 فقط، ومرة واحدة
        World d; d.init(); d.bodies.clear(); d.save = SaveData();
        d.hp = 0.001f; d.update(1 / 60.f, Input());
        CHECK(d.state == 0, "positive hp survives");
        d.hp = 0.f; d.update(1 / 60.f, Input());
        CHECK(d.state == 1 && d.save.deaths == 1, "hp=0 dies once");
        d.hp = -5.f; d.update(1 / 60.f, Input());
        CHECK(d.save.deaths == 1 && d.save.runs == 1, "no death double count");

        // إعادة البدء بعد الفوز: حالة نظيفة مع الاحتفاظ بالسجل
        World v; v.init(); v.bodies.clear(); v.save = SaveData();
        v.pos = V2(EXIT_X - 2, FR[3] * 16.f - 20); v.vel = V2();
        v.update(1 / 60.f, Input());
        CHECK(v.state == 2 && v.save.wins == 1, "win recorded");
        unsigned winsBefore = v.save.wins;
        v.init();
        CHECK(v.state == 0 && v.time == 0 && !v.runRecorded, "restart from win is clean");
        CHECK(v.save.wins == winsBefore && v.save.wins == 1, "restart keeps wins");
        v.hp = 0.f; v.update(1 / 60.f, Input());
        CHECK(v.save.runs == 2 && v.save.wins == 1 && v.save.deaths == 1, "second run counted separately");

        // حدود floorAt: الحد نفسه لطابق أعلى، وفوقه بكسلاً واحد للطابق التالي
        World f; f.init();
        CHECK(f.floorAt(FR[0] * 16.f) == 0, "floor0 at boundary");
        CHECK(f.floorAt(FR[0] * 16.f + 1.f) == 1, "just past boundary is floor1");
        CHECK(f.floorAt(FR[2] * 16.f) == 2, "floor2 boundary still floor2");
        CHECK(f.floorAt(FR[2] * 16.f + 1.f) == 3, "past floor2 is floor3");
        CHECK(f.floorAt(FR[3] * 16.f + 1.f) == 3, "bottom is floor3");
        CHECK(f.floorAt(-100.f) == 0, "above map is floor0");

        // الزعيم: القتل يُحتسب مرة واحدة فقط ويصدر الصوت مرة واحدة
        World b; b.init(); b.bodies.clear();
        b.pos = V2(60, FR[0] * 16.f - 20);
        b.spawn(MUTANT, b.pos.x + 80, FR[0] * 16.f);
        Body* m = findKind(b, MUTANT);
        CHECK(m && info(MUTANT).boss, "mutant is a boss");
        if (m) {
            int before = b.bossesDown;
            b.killBody(*m);
            b.killBody(*m);
            CHECK(b.bossesDown == before + 1, "boss counted once");
            int n = 0; for (uint8_t s : b.sfxq) if (s == SFX_BOSS_DOWN) n++;
            CHECK(n == 1, "bossdown sfx once (%d)", n);
        }

        // الحفظ: قيم فاسدة تُقصّ ولا تُنتج عدّادات مستحيلة
        SaveData s;
        CHECK(s.parse("version=1\nruns=-4\nwins=9\ndeaths=7\nbestTime=nan\n"), "corrupt counters parse");
        CHECK(s.runs == 0 && s.wins == 0 && s.deaths == 0, "counters clamped %d/%d/%d", s.runs, s.wins, s.deaths);
        CHECK(s.bestTime == 0, "nan time reset");
        SaveData t; t.parse("version=1\nruns=2\nwins=5\ndeaths=5\nbestTime=1e300\n");
        CHECK(t.wins == 2 && t.deaths == 2, "wins/deaths cannot exceed runs %d/%d", t.wins, t.deaths);
        CHECK(t.bestTime == 0, "absurd time reset");
        CHECK(t.bestLevel == 1, "level default");

        // HUD بعد إعادة تحميل الحفظ يعرض الأفضل
        World h; h.init(); h.save = t;
        char txt[128];
        hudBestText(txt, sizeof txt, h);
        CHECK(std::strcmp(txt, "BEST Lv.1") == 0, "hud best from save=%s", txt);
    }

    printf("\n%s\n", fails ? "FAILED" : "ALL PASSED");
    return fails ? 1 : 0;
}
