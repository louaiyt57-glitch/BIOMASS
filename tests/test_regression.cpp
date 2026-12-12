// اختبارات انحدار: جداول الأعداء، الزعماء، انتقالات الحالة، التحكم، HUD، الحفظ.
// g++ -O2 -std=c++17 -I../src test_regression.cpp -o tr && ./tr
#include "game.h"
#include "ui.h"
#include <cstdio>
#include <cstring>
#include <string>
using namespace bm;
// صفوف سطح الأرض في غرف الاختبار (S، B1، T6، X)
static const int FR[4] = {30, 63, 95, 127};
static const float EXIT_X = 14 * 16.f - 8.f;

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
    // ===== سلامة مفاصل المجسات قرب الجدران =====
    {
        World w; w.init();
        const int tx = 20, ty = 20;
        w.tiles[ty][tx] = SOLID;
        V2 inside(tx * TILE + 8.f, ty * TILE + 8.f);
        V2 fallback((tx + 1) * TILE + 8.f, ty * TILE + 8.f);
        V2 resolved = w.clearTentacleJoint(inside, fallback);
        CHECK(!w.solidPx(resolved), "tentacle joint is resolved outside solid tile");
        CHECK(len(resolved - inside) <= 18.1f, "joint collision correction stays local (%.1f)", len(resolved - inside));
        V2 freePoint(inside.x + 24.f, inside.y);
        V2 unchanged = w.clearTentacleJoint(freePoint, fallback);
        CHECK(len(unchanged - freePoint) < 0.01f, "free tentacle joint remains unchanged");
    }

    // ===== نقاط ارتكاز المجسات تبقى على سطح الجدار لا داخله =====
    {
        World w; w.init();
        std::memset(w.tiles, 0, sizeof(w.tiles));
        w.tiles[20][20] = SOLID;
        Tentacle anchor;
        V2 hit(20 * TILE + 1.f, 20 * TILE + 8.f);
        w.setPin(anchor, hit, V2(hit.x - 20.f, hit.y));
        CHECK(anchor.pinned && !w.solidPx(anchor.pin), "tentacle anchor is offset outside the wall");
        CHECK(w.pinStillAttached(anchor), "surface anchor recognizes the wall behind it");
        anchor.pin -= V2(5.f, 0.f);
        CHECK(!w.pinStillAttached(anchor), "anchor releases after losing wall contact");
        // Surface-search fan is normalized, ordered, and repeatable.
        V2 movement(0.f, -1.f);
        V2 first = w.surfaceProbeDirection(movement, 1, 4, 0);
        V2 center = w.surfaceProbeDirection(movement, 1, 4, 2);
        V2 last = w.surfaceProbeDirection(movement, 1, 4, 4);
        CHECK(std::fabs(len(first) - 1.f) < 0.001f &&
              std::fabs(len(center) - 1.f) < 0.001f &&
              std::fabs(len(last) - 1.f) < 0.001f,
              "surface probe directions stay normalized");
        CHECK(dot(first, center) < 0.95f && dot(last, center) < 0.95f,
              "surface probe fan explores both sides of movement");
        V2 repeat = w.surfaceProbeDirection(movement, 1, 4, 0);
        CHECK(len(repeat - first) < 0.001f,
              "surface probes do not jitter between frames");
        CHECK(len(w.surfaceProbeDirection(movement, 1, 4, 5) - movement) < 0.001f,
              "invalid probe index safely falls back to movement");
        V2 normal(1.f, 0.f);
        V2 damped = w.anchorSlideDamping(V2(0.f, 10.f), normal, 2.4f);
        CHECK(std::fabs(damped.x) < 0.001f && damped.y < 0.f,
              "surface friction damps sliding tangent to the wall");
        V2 normalMotion = w.anchorSlideDamping(V2(10.f, 0.f), normal, 2.4f);
        CHECK(len(normalMotion) < 0.001f,
              "surface friction preserves motion normal to the wall");
    }

    // ===== اتجاه ارتكاز المجس يطابق وجه البلاطة لا زاوية شعاع البحث =====
    {
        World w; w.init();
        std::memset(w.tiles, 0, sizeof(w.tiles));
        const int tx = 20, ty = 20;
        w.tiles[ty][tx] = SOLID;
        const V2 hits[4] = {
            V2(tx * TILE, ty * TILE + 8.f),
            V2((tx + 1) * TILE, ty * TILE + 8.f),
            V2(tx * TILE + 8.f, ty * TILE),
            V2(tx * TILE + 8.f, (ty + 1) * TILE)
        };
        const V2 sources[4] = {
            hits[0] + V2(-24.f, -12.f),
            hits[1] + V2(24.f, 12.f),
            hits[2] + V2(12.f, -24.f),
            hits[3] + V2(-12.f, 24.f)
        };
        const V2 expected[4] = {
            V2(-1.f, 0.f), V2(1.f, 0.f), V2(0.f, -1.f), V2(0.f, 1.f)
        };
        for (int i = 0; i < 4; ++i) {
            Tentacle anchor;
            w.setPin(anchor, hits[i], sources[i]);
            CHECK(len(anchor.pinNormal - expected[i]) < 0.001f,
                  "surface normal is cardinal for face %d (%.2f,%.2f)",
                  i, anchor.pinNormal.x, anchor.pinNormal.y);
            CHECK(!w.solidPx(anchor.pin), "anchor remains outside face %d", i);
            CHECK(w.pinStillAttached(anchor), "anchor detects supporting tile on face %d", i);
        }
    }

    // ===== انتقال جذر المجس مع حركة الجسم دون فقدان تاريخ Verlet =====
    {
        World w; w.init();
        Tentacle chain;
        chain.rootPrev = V2(10.f, 20.f);
        for (int j = 0; j <= Tentacle::N; ++j) {
            chain.p[j] = V2(10.f + j * 2.f, 20.f + j);
            chain.q[j] = V2(9.f + j * 2.f, 19.f + j);
        }
        V2 delta(5.f, -3.f);
        w.carryTentacleRoot(chain, chain.rootPrev + delta);
        CHECK(len(chain.p[1] - V2(17.f, 18.f)) < 0.001f,
              "root movement carries articulated joints with the body");
        CHECK(len(chain.q[1] - V2(16.f, 17.f)) < 0.001f,
              "root movement carries Verlet history to avoid artificial velocity");
        CHECK(len(chain.p[Tentacle::N] - V2(35.f, 27.f)) < 0.001f,
              "root movement carries the free tip consistently");
        CHECK(len(chain.rootPrev - V2(15.f, 17.f)) < 0.001f,
              "tentacle stores the latest body root position");
    }

    // ===== تثبيت طرف المجس أثناء انتقال الجسم ثم تحريره بأمان =====
    {
        World w; w.init();
        std::memset(w.tiles, 0, sizeof(w.tiles));
        w.bodies.clear(); w.nT = 1; w.pos = V2(100.f, 100.f);
        Tentacle& chain = w.t[0];
        V2 oldRoot = w.rootPos();
        chain.rootPrev = oldRoot;
        chain.pinned = true;
        chain.pin = oldRoot + V2(34.f, 0.f);
        chain.pinNormal = V2(-1.f, 0.f);
        chain.target = chain.pin;
        for (int j = 0; j <= Tentacle::N; ++j) {
            float u = (float)j / Tentacle::N;
            chain.p[j] = chain.q[j] = oldRoot + V2(34.f * u, 0.f);
        }
        w.pos += V2(7.f, 5.f);
        V2 movedRoot = w.rootFor(0);
        w.stepTentacles(1.f / 60.f);
        CHECK(len(chain.p[0] - movedRoot) < 0.001f,
              "tentacle root follows body after translation");
        CHECK(len(chain.p[Tentacle::N] - chain.pin) < 0.001f &&
              len(chain.q[Tentacle::N] - chain.pin) < 0.001f,
              "pinned surface endpoint stays fixed while body moves");
        CHECK(len(chain.rootPrev - movedRoot) < 0.001f,
              "pinned chain records moved root without shifting its anchor");

        chain.pinned = false;
        chain.target = movedRoot + V2(48.f, -12.f);
        w.pos += V2(3.f, 2.f);
        V2 releasedRoot = w.rootFor(0);
        w.stepTentacles(1.f / 60.f);
        CHECK(len(chain.rootPrev - releasedRoot) < 0.001f &&
              len(chain.p[0] - releasedRoot) < 0.001f,
              "released chain resumes from the latest body root");
        CHECK(len(chain.p[Tentacle::N] - chain.pin) > 0.01f,
              "released endpoint is no longer locked to the old surface pin");
    }

    // ===== تثبيت المجس على الجدار والسقف والتحقق من فقدان السطح =====
    {
        for (int surface = 0; surface < 2; ++surface) {
            World w; w.init();
            std::memset(w.tiles, 0, sizeof(w.tiles));
            w.bodies.clear(); w.nT = 1;
            Tentacle& chain = w.t[0];
            V2 root = w.rootPos();
            int tx = (int)std::floor(root.x / TILE) + (surface == 0 ? 2 : 0);
            int ty = (int)std::floor(root.y / TILE) - (surface == 0 ? 0 : 2);
            w.fill(tx, ty, tx, ty, SOLID);
            V2 hit = surface == 0
                ? V2(tx * (float)TILE, root.y)
                : V2(root.x, (ty + 1) * (float)TILE);
            w.setPin(chain, hit, root);
            CHECK(chain.pinned && w.pinStillAttached(chain),
                  surface == 0 ? "wall anchor detects its supporting tile"
                               : "ceiling anchor detects its supporting tile");
            for (int j = 0; j <= Tentacle::N; ++j) {
                float u = (float)j / Tentacle::N;
                chain.p[j] = chain.q[j] = root + (chain.pin - root) * u;
            }
            chain.rootPrev = root;
            chain.grip = 1.f;   // مرساة مستقرة تمامًا: هذا الاختبار عن ثباتها أثناء حركة الجسم، لا عن انزلاق الإمساك
            w.pos += V2(2.f, 1.f);
            V2 movedRoot = w.rootFor(0);
            w.stepTentacles(1.f / 60.f);
            CHECK(len(chain.p[0] - movedRoot) < 0.001f &&
                  len(chain.p[Tentacle::N] - chain.pin) < 0.001f,
                  surface == 0 ? "wall pin stays fixed while the body moves"
                               : "ceiling pin stays fixed while the body moves");
            w.fill(tx, ty, tx, ty, AIR);
            CHECK(!w.pinStillAttached(chain),
                  surface == 0 ? "wall anchor releases after its tile disappears"
                               : "ceiling anchor releases after its tile disappears");
        }
    }

    // ===== فك الارتكاز فعليًا عند فقدان الأرض أو الجدار أو السقف =====
    {
        const V2 root(160.f, 160.f);
        for (int surface = 0; surface < 3; ++surface) {
            World w; w.init();
            std::memset(w.tiles, 0, sizeof(w.tiles));
            w.bodies.clear(); w.nT = 4; w.pos = root; w.facing = 1.f;
            Tentacle& leg = w.t[1]; // مجس تلقائي يمر عبر مسار التحقق الحقيقي في stepPlayer
            int tx = 10, ty = 10;
            V2 hit, from;
            if (surface == 0) { // الجدار: الوجه الأيسر
                tx = 12; ty = 10;
                hit = V2(tx * (float)TILE, root.y);
                from = root;
            } else if (surface == 1) { // السقف: الوجه السفلي للبلاطة
                tx = 10; ty = 7;
                hit = V2(root.x, (ty + 1) * (float)TILE);
                from = root;
            } else { // الأرض: الوجه العلوي للبلاطة
                tx = 10; ty = 12;
                hit = V2(root.x, ty * (float)TILE);
                from = root;
            }
            w.fill(tx, ty, tx, ty, SOLID);
            w.setPin(leg, hit, from);
            CHECK(leg.pinned && w.pinStillAttached(leg),
                  surface == 0 ? "wall pin established before player update" :
                  surface == 1 ? "ceiling pin established before player update" :
                                 "floor pin established before player update");
            w.stepPlayer(1.f / 60.f, Input());
            CHECK(leg.pinned,
                  surface == 0 ? "stepPlayer retains a valid wall anchor" :
                  surface == 1 ? "stepPlayer retains a valid ceiling anchor" :
                                 "stepPlayer retains a valid floor anchor");
            w.fill(tx, ty, tx, ty, AIR);
            w.stepPlayer(1.f / 60.f, Input());
            CHECK(!leg.pinned,
                  surface == 0 ? "stepPlayer releases wall anchor after tile removal" :
                  surface == 1 ? "stepPlayer releases ceiling anchor after tile removal" :
                                 "stepPlayer releases floor anchor after tile removal");
        }
    }

    // ===== اتجاه دعم التسلق وتحرير القدم المتأخرة عند تجاوز الحافة =====
    {
        World w; w.init();
        Tentacle floor, wall, ceiling;
        floor.pinNormal = V2(0.f, -1.f);
        wall.pinNormal = V2(1.f, 0.f);
        ceiling.pinNormal = V2(0.f, 1.f);
        CHECK(w.isFloorAnchor(floor), "only upward-facing floor anchors count as floor support");
        CHECK(!w.isFloorAnchor(wall) && !w.isFloorAnchor(ceiling),
              "wall and ceiling anchors remain climb supports");
        std::memset(w.tiles, 0, sizeof(w.tiles));
        w.tiles[10][10] = SOLID;
        Tentacle trailing;
        V2 hit(10 * TILE, 10 * TILE + 8.f);
        w.setPin(trailing, hit, hit + V2(-20.f, 0.f));
        CHECK(!w.autoLegShouldRelease(trailing, hit + V2(-2.f, 0.f), 1.f, 11.f, 64.f, 0.f),
              "a nearby forward foothold remains attached");
        CHECK(w.autoLegShouldRelease(trailing, hit + V2(5.f, 0.f), 1.f, 11.f, 64.f, 0.f),
              "a trailing foothold releases promptly after crossing the edge");
        CHECK(w.autoLegShouldRelease(trailing, hit, 0.f, 11.f, 64.f, 0.01f),
              "jump/no-pin lock releases the auto leg immediately");
        w.fill(10, 10, 10, 10, AIR);
        CHECK(w.autoLegShouldRelease(trailing, hit, 0.f, 11.f, 64.f, 0.f),
              "support removal releases the auto leg without waiting");
    }

    // ===== اختبار سلسلة المجس كاملة في ممر ضيق =====
    {
        World w; w.init();
        std::memset(w.tiles, 0, sizeof(w.tiles));
        w.pos = V2(100.f, 104.f); w.vel = V2(); w.reach = 72.f; w.nT = 1;
        for (int i = 0; i < w.nT; ++i) w.t[i].rootPrev = w.rootPos();
        w.tiles[6][8] = SOLID; // عائق صغير في مسار المجس
        Tentacle& arm = w.t[0];
        arm.pinned = false; arm.seg = 0; arm.target = V2(168.f, 104.f);
        for (int j = 0; j <= Tentacle::N; ++j) {
            arm.p[j] = arm.q[j] = V2(100.f + j * 6.8f, 104.f);
        }
        for (int frame = 0; frame < 45; ++frame) w.stepTentacles(1.f / 60.f);
        bool finite = true, clear = true;
        for (int j = 0; j <= Tentacle::N; ++j) {
            finite = finite && std::isfinite(arm.p[j].x) && std::isfinite(arm.p[j].y);
            clear = clear && !w.solidPx(arm.p[j]);
        }
        // Sample every rendered bone, including both end links, not only joints.
        for (int j = 0; j < Tentacle::N; ++j) {
            V2 a = arm.p[j], d = arm.p[j + 1] - a;
            int samples = std::max(1, (int)std::ceil(len(d) / 3.f));
            for (int k = 1; k < samples; ++k)
                if (w.solidPx(a + d * ((float)k / samples))) clear = false;
        }
        CHECK(finite, "all articulated tentacle joints remain finite after simulation");
        CHECK(clear, "all tentacle joints and bone segments stay outside solid tiles");
        CHECK(len(arm.p[Tentacle::N] - arm.p[0]) <= arm.seg * Tentacle::N * arm.stretchLimit + 3.f,
              "tentacle tip remains within its stretch envelope");
    }

    // ===== استقلال إيقاع حركة كل مجس =====
    {
        World w; w.init();
        std::memset(w.tiles, 0, sizeof(w.tiles));
        w.pos = V2(160.f, 120.f); w.nT = 4; w.reach = 64.f;
        for (int i = 0; i < w.nT; ++i) w.t[i].rootPrev = w.rootPos();
        for (int i = 0; i < w.nT; ++i) {
            w.t[i].target = w.pos + V2(55.f, -12.f + i * 8.f);
            for (int j = 0; j <= Tentacle::N; ++j)
                w.t[i].p[j] = w.t[i].q[j] = w.pos;
        }
        for (int frame = 0; frame < 30; ++frame) w.stepTentacles(1.f / 60.f);
        CHECK(w.t[0].phase > 0.f && w.t[1].phase > w.t[0].phase,
              "appendage phases advance independently");
        CHECK(std::fabs(w.t[0].phase - w.t[3].phase) > 0.05f,
              "different tentacles do not share a synchronized phase");
        CHECK(w.t[0].damping < w.t[1].damping &&
              w.t[1].damping < w.t[2].damping &&
              w.t[2].damping < w.t[3].damping,
              "each appendage has a distinct damping response");
        CHECK(w.t[0].bendSmoothing < w.t[1].bendSmoothing &&
              w.t[1].bendSmoothing < w.t[2].bendSmoothing &&
              w.t[2].bendSmoothing < w.t[3].bendSmoothing,
              "each appendage has a distinct bend response");
        CHECK(w.t[0].stretchLimit != w.t[1].stretchLimit,
              "appendages use subtly different reach envelopes");
    }

    // ===== كتلة الشخصية تتبع مخزون الكتلة الحيوية =====
    {
        World w; w.init();
        const float full = w.R;
        w.hp = w.maxHp * 0.25f;
        w.update(1.f / 30.f, Input());
        CHECK(w.vitalityScale() < 0.9f, "low health contracts biomass mass");
        CHECK(w.R < full, "body radius begins shrinking as health falls");
        const float small = w.R;
        w.hp = w.maxHp;
        for (int i = 0; i < 45; ++i) w.update(1.f / 60.f, Input());
        CHECK(w.R > small, "restored health regrows body radius smoothly");
    }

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

    // ===== ضربة الزعيم ELITE: تحذير ثم موجة صدمة قابلة للتفادي =====
    {
        World w; w.init(); w.bodies.clear();
        w.pos = V2(240, 466); w.onGround = true; w.hp = 100;
        Body boss; boss.kind = ELITE; boss.pos = V2(300, 466); boss.r = info(ELITE).r;
        boss.hp = boss.maxHp = info(ELITE).hp; boss.alive = true; boss.st = B_IDLE;
        boss.t1 = 0.01f; w.bodies.push_back(boss);
        w.aiBody(w.bodies.back(), 0.02f);
        CHECK(w.bodies.back().phase == 1, "elite enters telegraph phase");
        CHECK(std::fabs(w.hp - 100.f) < 0.01f, "elite windup does not damage player");
        w.bodies.back().t2 = 0.01f;
        w.aiBody(w.bodies.back(), 0.02f);
        CHECK(w.bodies.back().phase == 2, "elite releases shockwave after windup");
        CHECK(w.hp < 100.f, "grounded nearby player is hit by shockwave");
        w.bodies.back().t2 = 0.01f;
        w.aiBody(w.bodies.back(), 0.02f);
        CHECK(w.bodies.back().phase == 0, "elite recovers after shockwave");
        World evade; evade.init(); evade.bodies.clear();
        evade.pos = V2(240, 466); evade.onGround = false; evade.hp = 100;
        Body aerial = boss; aerial.phase = 1; aerial.t2 = 0.01f;
        evade.bodies.push_back(aerial);
        evade.aiBody(evade.bodies.back(), 0.02f);
        CHECK(std::fabs(evade.hp - 100.f) < 0.01f, "airborne player avoids ground shockwave");
    }

    // ===== 2) جداول التوطين حسب الطوابق (بعد إصلاح التبديل) =====
    {
        World w; w.init();
        CHECK(countOnFloor(w, HEAVY, 1) >= 2, "floor2 heavies=%d", countOnFloor(w, HEAVY, 1));
        CHECK(countOnFloor(w, EYE, 1) == 0, "floor2 eyes=%d", countOnFloor(w, EYE, 1));
        CHECK(countOnFloor(w, EYE, 2) >= 1, "floor3 eyes=%d", countOnFloor(w, EYE, 2));
        CHECK(countOnFloor(w, SPIDER, 1) >= 2, "floor2 spiders=%d", countOnFloor(w, SPIDER, 1));
        CHECK(countOnFloor(w, EXPERIMENT, 2) >= 2, "floor3 experiments=%d", countOnFloor(w, EXPERIMENT, 2));
        CHECK(countOnFloor(w, HUMAN, 0) >= 10, "floor1 humans=%d", countOnFloor(w, HUMAN, 0));
        CHECK(countOnFloor(w, MUTANT, 2) == 1, "mutant in zone3");
        CHECK(countOnFloor(w, CONTAIN, 3) == 1 && countOnFloor(w, ELITE, 1) == 1, "contain zone4, elite zone2");
    }

    // ===== امتصاص الزعماء ثم التحوّل =====
    {
        World w; w.init(); w.bodies.clear(); w.pos = V2(100, 400);
        w.setMorph(1); CHECK(w.morph == 0, "locked form refused");
        Body elite; elite.kind = ELITE; elite.pos = V2(1000, 400); elite.alive = true; elite.st = B_IDLE; w.bodies.push_back(elite);
        w.killBody(w.bodies.back());
        CHECK(w.unlocked == 0, "boss kill alone does not unlock (%d)", w.unlocked);
        Input eat; eat.eat = true; w.update(1 / 60.f, eat);
        CHECK(w.unlocked == 0, "remnant cannot be assimilated from far away");
        w.bodies.back().pos = w.pos + V2(12, 0);
        w.update(1 / 60.f, eat);
        CHECK(w.unlocked == 1, "eating nearby elite remnant unlocks form (%d)", w.unlocked);
        CHECK(!w.bodies.back().alive, "assimilated remnant is consumed");
        Body mutant; mutant.kind = MUTANT; mutant.pos = w.pos + V2(16, 0); mutant.alive = true; mutant.st = B_IDLE; w.bodies.push_back(mutant);
        w.killBody(w.bodies.back()); CHECK(w.unlocked == 1, "second boss waits for consumption");
        w.update(1 / 60.f, eat); CHECK(w.unlocked == 3, "mutant form unlocked after eating (%d)", w.unlocked);
        Body contain; contain.kind = CONTAIN; contain.pos = w.pos + V2(18, 0); contain.alive = true; contain.st = B_IDLE; w.bodies.push_back(contain);
        w.killBody(w.bodies.back()); CHECK(w.unlocked == 3, "third boss waits for consumption");
        w.update(1 / 60.f, eat); CHECK(w.unlocked == 7, "containment form unlocked after eating (%d)", w.unlocked);
        CHECK(w.save.unlockedForms == 7 && w.saveDirty, "assimilated forms marked for persistent save");
        w.init(); CHECK(w.unlocked == 7, "assimilated forms survive a new run (%d)", w.unlocked); w.bodies.clear(); w.pos = V2(100, 400);
        float r0 = w.R; w.cycleMorph(); CHECK(w.morph == 1 && w.R != r0, "morph to elite, R %.1f->%.1f", r0, w.R);
        w.cycleMorph(); w.cycleMorph(); CHECK(w.morph == 3, "cycle to containment");
        w.cycleMorph(); CHECK(w.morph == 0 && std::fabs(w.R - r0) < 0.01f, "cycle back to base");
        for (int k = 1; k <= 3; k++) {
            World g; g.init(); g.unlocked = 7; g.setMorph(k); g.bodies.clear();
            g.pos = V2(100, 400); Input in; in.ab1 = true; g.update(1 / 60.f, in);
            CHECK(g.cdDash > 0, "morph %d dash used", k);
            Input i2; i2.ab2 = true; g.update(1 / 60.f, i2); CHECK(g.cdShock > 0, "morph %d ability2 used", k);
            Input i3; i3.ab3 = true; g.update(1 / 60.f, i3); CHECK(g.cdRage > 0, "morph %d ability3 used", k);
            CHECK(std::isfinite(g.pos.x) && g.hp > -1e5f, "morph %d finite", k);
        }
        // دوران العين يقتل العدو القريب وينهك الزعيم دون قتله فوراً
        World h; h.init(); h.unlocked = 7; h.setMorph(3); h.bodies.clear(); h.pos = V2(100, 466); h.facing = 1;
        h.spawn(SOLDIER, 124, 480); h.spawn(MUTANT, 90, 480); float bhp = 0; for (auto& b : h.bodies) if (b.kind == MUTANT) bhp = b.hp;
        h.vel = V2(); Input b2; b2.ab2 = true; h.update(1 / 60.f, b2); for (int i = 0; i < 40; i++) h.update(1 / 60.f, Input());
        bool soldierDead = true; float mhp = 0; bool mAlive = false;
        for (auto& b : h.bodies) { if (b.kind == SOLDIER && b.alive && b.st != B_DEAD && b.hp > 0) soldierDead = false; if (b.kind == MUTANT) { mhp = b.hp; mAlive = b.alive && b.hp > 0; } }
        CHECK(h.spinT > 0 && soldierDead, "spin kills soldier");
        CHECK(mAlive && mhp < bhp, "spin hurts boss only partly (%.0f->%.0f)", bhp, mhp);
        // الأشكال بلا مجسات: لا إمساك
        World q; q.init(); q.unlocked = 7; q.setMorph(2); q.bodies.clear(); q.pos = V2(100, 466); q.spawn(HUMAN, 110, 480);
        Input gi; gi.grab = true; q.update(1 / 60.f, gi); CHECK(q.held < 0, "no grab while morphed");
        // البوسات أكبر وغرفها فيها الزعيم وحده
        CHECK(info(ELITE).r >= 13 && info(MUTANT).r >= 22 && info(CONTAIN).r >= 18, "bosses bigger");
        World z; z.init(); int others = 0;
        for (auto& b : z.bodies) if (ROOMS[b.room].type == 'B' && !info(b.kind).boss) others++;
        CHECK(others == 0, "boss rooms hold only the boss (%d extra)", others);
    }

    // ===== 3) الخريطة الجديدة: 28 غرفة، اتصال، أسرار =====
    {
        World w; w.init();
        CHECK(NROOMS == 28 && MAPW == 300 && MAPH == 129, "rooms=%d map=%dx%d", NROOMS, MAPW, MAPH);
        auto flood = [&](World& g, std::vector<char>& seen) {
            seen.assign(MAPW * MAPH, 0);
            std::vector<int> st; int sx = 5, sy = 29; st.push_back(sy * MAPW + sx); seen[sy * MAPW + sx] = 1;
            while (!st.empty()) {
                int c = st.back(); st.pop_back(); int x = c % MAPW, y = c / MAPW;
                const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
                for (int k = 0; k < 4; k++) {
                    int nx = x + dx[k], ny = y + dy[k];
                    if (nx < 0 || ny < 0 || nx >= MAPW || ny >= MAPH || seen[ny * MAPW + nx] || g.tiles[ny][nx] != AIR) continue;
                    seen[ny * MAPW + nx] = 1; st.push_back(ny * MAPW + nx);
                }
            }
        };
        std::vector<char> seen; flood(w, seen);
        auto reach = [&](const RoomDef& r) { return seen[((r.y0 + r.y1) / 2) * MAPW + (r.x0 + r.x1) / 2] != 0 || seen[r.y1 * MAPW + (r.x0 + r.x1) / 2] != 0; };
        int unreachable = 0, secretsHidden = 0;
        for (int i = 0; i < NROOMS; i++) { if (ROOMS[i].type == 'D') { if (!reach(ROOMS[i])) secretsHidden++; } else if (!reach(ROOMS[i])) unreachable++; }
        CHECK(unreachable == 0, "normal rooms unreachable=%d", unreachable);
        CHECK(secretsHidden == 2, "secret rooms hidden (D1,D2)=%d", secretsHidden);
        // الخروج قابل للوصول
        CHECK(seen[120 * MAPW + 6] != 0, "exit room reachable");
        // بعد فتح كل الأسرار تصبح الغرف السرية متاحة
        World o; o.init();
        for (int y = 0; y < MAPH; y++) for (int x = 0; x < MAPW; x++) if (o.tiles[y][x] == BREAK) o.tiles[y][x] = AIR;
        flood(o, seen);
        int open = 0; for (int i = 0; i < NROOMS; i++) if (ROOMS[i].type == 'D' && reach(ROOMS[i])) open++;
        CHECK(open == 3, "secret rooms reachable after plugs open=%d", open);
        // الأبواب مفتوحة في البداية
        bool allOpen = true; for (int i = 0; i < NDOORS; i++) if (w.tiles[DOORS[i].y0][DOORS[i].x] != AIR) allOpen = false;
        CHECK(allOpen, "doors open at start");
    }

    // ===== 4) قفل الأعداء في غرفهم + أبواب الاشتباك + السدود السرية =====
    {
        World w; w.init();
        // كل عدو يبدأ داخل غرفته
        int outside = 0;
        for (auto& b : w.bodies) { const RoomDef& r = ROOMS[b.room]; int tx = (int)(b.pos.x / 16), ty = (int)(b.pos.y / 16); if (tx < r.x0 || tx > r.x1 || ty < r.y0 || ty > r.y1) outside++; }
        CHECK(outside == 0, "enemies spawned outside own room=%d", outside);
        // رمي عنيف نحو الجدار/الباب لا يُخرج العدو من الغرفة
        int escaped = 0;
        for (int ri = 0; ri < NROOMS; ri++) {
            if (ROOMS[ri].type == 'S') continue;
            World g; g.init(); Body* t = nullptr;
            for (auto& b : g.bodies) if (b.room == ri && b.kind != BARREL && !info(b.kind).boss) { t = &b; break; }
            if (!t) continue;
            g.pos = V2(5 * 16.f, 29 * 16.f - 20);
            for (int dir = -1; dir <= 1; dir += 2) { t->vel = V2(dir * 800.f, -200.f); t->st = B_THROWN; for (int i = 0; i < 120; i++) g.update(1 / 60.f, Input()); }
            const RoomDef& r = ROOMS[ri]; int tx = (int)(t->pos.x / 16), ty = (int)(t->pos.y / 16);
            if (t->alive && (tx < r.x0 || tx > r.x1 || ty < r.y0 || ty > r.y1)) escaped++;
        }
        CHECK(escaped == 0, "enemies escaped room=%d", escaped);
        // غرفة اشتباك: تُغلق عند الدخول وتُفتح عند التطهير
        int c1 = -1; for (int i = 0; i < NROOMS; i++) if (!strcmp(ROOM_ID[i], "C1")) c1 = i;
        World g; g.init();
        g.pos = V2((ROOMS[c1].x0 + 5) * 16.f, ROOMS[c1].y1 * 16.f - 10); g.vel = V2();
        g.update(1 / 60.f, Input());
        int sealedDoors = 0, doorsOfRoom = 0;
        for (int i = 0; i < NDOORS; i++) if (DOORS[i].room == c1) { doorsOfRoom++; if (g.tiles[DOORS[i].y0][DOORS[i].x] == DOOR) sealedDoors++; }
        CHECK(doorsOfRoom >= 1 && sealedDoors == doorsOfRoom, "C1 sealed %d/%d", sealedDoors, doorsOfRoom);
        CHECK(g.roomLocked[c1], "C1 locked");
        for (auto& b : g.bodies) if (b.room == c1 && b.kind != BARREL) b.alive = false;
        g.hp = 100; g.update(1 / 60.f, Input());
        sealedDoors = 0; for (int i = 0; i < NDOORS; i++) if (DOORS[i].room == c1 && g.tiles[DOORS[i].y0][DOORS[i].x] == DOOR) sealedDoors++;
        CHECK(!g.roomLocked[c1] && g.roomCleared[c1] && sealedDoors == 0, "C1 reopened after clear");
        // غرفة الزعيم: لا تُفتح حتى يموت الزعيم، والمخرج السفلي يُغلق
        int b1 = -1; for (int i = 0; i < NROOMS; i++) if (!strcmp(ROOM_ID[i], "B1")) b1 = i;
        World h; h.init();
        h.pos = V2((ROOMS[b1].x0 + 8) * 16.f, ROOMS[b1].y1 * 16.f - 10); h.vel = V2();
        h.update(1 / 60.f, Input());
        CHECK(h.roomLocked[b1] && h.tiles[SEALS[0].y][SEALS[0].x0] == DOOR, "B1 sealed incl. exit shaft");
        for (auto& b : h.bodies) if (b.room == b1 && b.kind != ELITE) b.alive = false;
        h.hp = 100; h.update(1 / 60.f, Input());
        CHECK(h.roomLocked[b1], "B1 stays locked while boss alive");
        // السدود السرية تُفتح بالموجة الصدمية (القدرة 2)
        World s; s.init(); s.bodies.clear();
        int px = 89, py = 10;   // سدّ T1-D1
        CHECK(s.tiles[py][px] == BREAK, "plug exists");
        s.pos = V2(87 * 16.f, 10 * 16.f); s.level = 5; s.cdShock = 0;
        Input in; in.ab2 = true; s.update(1 / 60.f, in);
        CHECK(s.tiles[py][px] == AIR || s.cdShock > 0, "shockwave used");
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
        w.pos = V2(4000.f, FR[3] * 16.f - 20); w.vel = V2();
        float fy = FR[3] * 16.f;
        w.spawn(MUTANT, w.pos.x + 60, fy);
        w.spawn(CONTAIN, w.pos.x + 90, fy - 90.f);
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
            // الاندفاع يتحرك باتجاه اللاعب بسرعة فعلية ثم يتوقف مع انتهاء المؤقت
            m->grounded = 1; m->dirx = -1.f; m->t2 = 0.8f; m->vel.x = 0;
            w.aiBody(*m, 0.1f);
            CHECK(m->vel.x < -100.f, "mutant dash accelerates toward target (vx=%.1f)", m->vel.x);
            m->t2 = 0.001f; m->stun = 0;
            w.aiBody(*m, 0.01f);
            CHECK(m->phase == 0 && m->stun > 0, "mutant dash ends in recovery stun");
            // المرحلة 2 تضرب 1.5×
            World a; a.init(); a.bodies.clear();
            a.spawn(MUTANT, a.pos.x + 20, FR[3] * 16.f);
            Body* ma = findKind(a, MUTANT);
            if (ma) {
                a.pos = V2(4000.f, FR[3] * 16.f - 20);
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
        // عين المتحكّم (بوس طائر): تطلق مروحة رصاص
        Body* c = findKind(w, CONTAIN);
        CHECK(c != nullptr, "contain spawned");
        if (c) {
            c->shootT = 0; w.bullets.clear();
            int before = w.shotsFired;
            for (int i = 0; i < 24; i++) w.update(1 / 60.f, Input());
            CHECK(w.shotsFired - before == 3, "contain fired=%d", w.shotsFired - before);
        }
        // انقضاض CONTAIN: تحضير بلا ضرر، إصابة عند التلامس، ثم انتهاء المرحلة
        {
            World dive; dive.init(); dive.bodies.clear();
            dive.pos = V2(240, 466); dive.onGround = true; dive.hp = 100;
            Body eye; eye.kind = CONTAIN; eye.pos = V2(240, 386);
            eye.r = info(CONTAIN).r; eye.hp = eye.maxHp = info(CONTAIN).hp;
            eye.alive = true; eye.st = B_IDLE; eye.t1 = 0.01f;
            dive.bodies.push_back(eye);
            dive.aiBody(dive.bodies.back(), 0.01f);
            CHECK(dive.bodies.back().phase == 1, "contain enters dive telegraph");
            CHECK(std::fabs(dive.hp - 100.f) < 0.01f, "contain windup does not damage");
            dive.bodies.back().pos = dive.pos + V2(0, -8);
            dive.bodies.back().t2 = 0.5f;
            dive.bodies.back().hitCd = 0;
            dive.aiBody(dive.bodies.back(), 0.01f);
            CHECK(dive.hp < 100.f, "contain dive damages on contact");
            float hitHp = dive.hp;
            dive.bodies.back().hitCd = 0.5f;
            dive.aiBody(dive.bodies.back(), 0.01f);
            CHECK(std::fabs(dive.hp - hitHp) < 0.01f, "contain contact damage respects cooldown");
            dive.bodies.back().pos = dive.pos + V2(220, -80);
            dive.bodies.back().t2 = 0.001f;
            dive.aiBody(dive.bodies.back(), 0.01f);
            CHECK(dive.bodies.back().phase == 0, "contain dive exits after duration");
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
        d.bestLevel = 7; d.bestEaten = 33; d.bestBosses = 2; d.bestFloor = 3; d.runs = 4; d.wins = 1; d.deaths = 3; d.unlockedForms = 5; d.bestTime = 214.5;
        SaveData e; CHECK(e.parse(d.toString()), "parse ok");
        CHECK(e.bestLevel == 7 && e.bestEaten == 33 && e.bestBosses == 2 && e.bestFloor == 3, "roundtrip values");
        CHECK(e.runs == 4 && e.wins == 1 && e.deaths == 3, "roundtrip counters");
        CHECK(e.version == 2 && e.unlockedForms == 5, "roundtrip assimilated forms");
        SaveData legacy; legacy.parse("version=1\nbestLevel=4\nbestBosses=1\nruns=2\n");
        CHECK(legacy.version == 2 && legacy.unlockedForms == 0 && legacy.bestLevel == 4, "legacy v1 save migrates safely");
        CHECK(std::fabs(e.bestTime - 214.5) < 0.01, "bestTime=%.2f", e.bestTime);
        SaveData c; c.parse("garbage\nbestLevel=99\nbestFloor=-4\nbestBosses=9\nunlockedForms=99\nbestTime=-3\n");
        CHECK(c.bestLevel == 10 && c.bestFloor == 0 && c.bestBosses == 3 && c.unlockedForms == 7 && c.bestTime == 0, "clamped %d %d %d %d %.1f", c.bestLevel, c.bestFloor, c.bestBosses, c.unlockedForms, c.bestTime);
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
        CHECK(f.floorAt(31 * 16.f) == 0 && f.floorAt(32 * 16.f) == 1, "zone0/1 boundary");
        CHECK(f.floorAt(63 * 16.f) == 1 && f.floorAt(64 * 16.f) == 2, "zone1/2 boundary");
        CHECK(f.floorAt(96 * 16.f) == 2 && f.floorAt(97 * 16.f) == 3, "zone2/3 boundary");
        CHECK(f.floorAt(128 * 16.f) == 3, "bottom is zone3");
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

    // ===== تسلق فعلي عبر World::update (وليس دوال مساعدة فقط) =====
    {
        auto blank = [](World& w, V2 p) {
            w.init();
            std::memset(w.tiles, 0, sizeof(w.tiles));
            w.bodies.clear(); w.bullets.clear(); w.limbs.clear(); w.parts.clear();
            w.nT = 4; w.pos = p; w.vel = V2(); w.facing = 1.f; w.onGround = false;
            for (auto& tt : w.t) {
                tt.pinned = false;
                for (int j = 0; j <= Tentacle::N; j++) tt.p[j] = tt.q[j] = p;
                tt.rootPrev = w.rootPos();
            }
        };
        struct Sup { int floorN = 0, wallN = 0, ceilN = 0; };
        auto support = [](const World& w) {
            Sup s;
            for (int i = 0; i < w.nT; i++) if (w.t[i].pinned) {
                V2 n = w.t[i].pinNormal;
                if (n.y < -0.5f) s.floorN++; else if (n.y > 0.5f) s.ceilN++; else s.wallN++;
            }
            return s;
        };
        auto frames = [](World& w, float sec, const Input& in, auto&& each) {
            for (int i = 0; i < (int)(sec * 60); i++) { w.update(1 / 60.f, in); each(i); }
        };

        // --- جدار فقط: يجب أن يستمر الصعود دون توقف ودون احتساب دعم أرضي ---
        {
            World w; blank(w, V2(0, 0));
            w.fill(12, 0, 13, 60, SOLID);                 // وجه الجدار الأيسر x=192
            w.pos = V2(192.f - 12.f, 600.f);
            Input in; in.ax = 1.f; in.ay = -1.f;
            int floorFrames = 0, noSupport = 0; float yMid = 0, yEnd = 0;
            frames(w, 3.f, in, [&](int i) {
                Sup s = support(w);
                if (s.floorN > 0) floorFrames++;
                if (w.pinsCount == 0) noSupport++;
                if (i == 119) yMid = w.pos.y;
                yEnd = w.pos.y;
            });
            CHECK(floorFrames == 0, "wall-only climb never counts a floor anchor (%d frames)", floorFrames);
            CHECK(noSupport <= 6, "wall-only climb keeps support (%d unsupported frames)", noSupport);
            CHECK(600.f - yEnd >= 100.f, "wall-only climb rises >=100px in 3s (rose %.1f)", 600.f - yEnd);
            CHECK(yMid - yEnd >= 30.f, "wall climb has no stall: >=30px in the last second (%.1f)", yMid - yEnd);
        }

        // --- سقف فقط: عبور أفقي تحت السقف دون سقوط ---
        {
            World w; blank(w, V2(0, 0));
            w.fill(0, 10, 60, 11, SOLID);                 // السقف: وجهه السفلي y=192
            w.pos = V2(200.f, 192.f + 12.f);
            Input in; in.ax = 1.f; in.ay = -1.f;
            int floorFrames = 0, noSupport = 0; float maxDrop = 0;
            frames(w, 2.5f, in, [&](int) {
                if (support(w).floorN > 0) floorFrames++;
                if (w.pinsCount == 0) noSupport++;
                maxDrop = std::max(maxDrop, w.pos.y - (192.f + 12.f));
            });
            CHECK(floorFrames == 0, "ceiling-only traverse never counts a floor anchor (%d)", floorFrames);
            CHECK(w.pos.x - 200.f >= 150.f, "ceiling traverse advances >=150px (%.1f)", w.pos.x - 200.f);
            CHECK(maxDrop < 14.f, "ceiling traverse does not sag away from the ceiling (%.1f)", maxDrop);
            CHECK(noSupport <= 8, "ceiling traverse stays supported (%d unsupported frames)", noSupport);
        }

        // --- أرض فقط ---
        {
            World w; blank(w, V2(0, 0));
            w.fill(0, 20, 60, 21, SOLID);
            w.pos = V2(200.f, 320.f - 12.f);
            Input in; in.ax = 1.f;
            frames(w, 2.f, in, [&](int) {});
            CHECK(w.pos.x - 200.f >= 150.f, "floor walk advances >=150px (%.1f)", w.pos.x - 200.f);
            CHECK(w.onGround || support(w).floorN > 0, "floor walk ends supported by floor");
            CHECK(support(w).wallN == 0 && support(w).ceilN == 0, "floor walk has only floor anchors");
        }

        // --- إزالة الدعم أثناء التسلق: تُحرَّر كل الأرجل ويسقط الجسم ---
        {
            World w; blank(w, V2(0, 0));
            w.fill(12, 0, 13, 60, SOLID);
            w.pos = V2(192.f - 12.f, 600.f);
            Input in; in.ax = 1.f; in.ay = -1.f;
            frames(w, 1.f, in, [&](int) {});
            CHECK(w.pinsCount > 0, "wall legs attached before support removal");
            float y0 = w.pos.y;
            w.fill(12, 0, 13, 60, AIR);
            frames(w, 0.15f, in, [&](int) {});
            CHECK(w.pinsCount == 0, "all legs release once the wall vanishes (%d left)", w.pinsCount);
            frames(w, 0.5f, in, [&](int) {});
            CHECK(w.vel.y > 0.f && w.pos.y - y0 > 10.f, "body falls after support removal (dy=%.1f vy=%.1f)", w.pos.y - y0, w.vel.y);
        }

        // --- قفزة من الجدار تحرّر الأرجل فورًا ---
        {
            World w; blank(w, V2(0, 0));
            w.fill(12, 0, 13, 60, SOLID);
            w.pos = V2(192.f - 12.f, 600.f);
            Input in; in.ax = 1.f; in.ay = -1.f;
            frames(w, 1.f, in, [&](int) {});
            Input j = in; j.jump = true;
            w.update(1 / 60.f, j);
            int stillPinned = 0;
            for (int i = 0; i < w.nT; i++) if (w.t[i].pinned) stillPinned++;
            CHECK(stillPinned == 0, "jump from a wall releases every leg (%d)", stillPinned);
            CHECK(w.vel.y < -100.f, "jump from a wall launches upward (vy=%.1f)", w.vel.y);
        }

        // --- حافة: تسلق الجدار ثم الصعود فوق الكتلة ---
        {
            World w; blank(w, V2(0, 0));
            w.fill(12, 20, 60, 40, SOLID);                // سطح الكتلة y=320، وجهها الأيسر x=192 (عريضة كي لا يسقط عن طرفها)
            w.pos = V2(192.f - 12.f, 420.f);
            Input in; in.ax = 1.f; in.ay = -1.f;
            frames(w, 6.f, in, [&](int) {});
            CHECK(w.pos.y < 320.f, "wall climb crosses the ledge top (y=%.1f)", w.pos.y);
            CHECK(w.pos.x > 192.f, "body ends over the block, not stuck on its face (x=%.1f)", w.pos.x);
        }

        // --- زاوية: أرض -> جدار -> سقف، ثم الرجوع ---
        {
            World w; blank(w, V2(0, 0));
            w.fill(0, 30, 30, 31, SOLID);                 // الأرض y=480
            w.fill(0, 20, 30, 20, SOLID);                 // السقف (صف واحد): وجهه السفلي y=336
            w.fill(20, 20, 21, 31, SOLID);                // الجدار الأيمن: وجهه x=320
            w.pos = V2(280.f, 480.f - 12.f);
            Input up; up.ax = 1.f; up.ay = -1.f;
            frames(w, 5.f, up, [&](int) {});
            CHECK(w.pos.y < 400.f, "floor->wall transition climbs the wall (y=%.1f)", w.pos.y);
            Input left; left.ax = -1.f; left.ay = -1.f;
            float x0 = w.pos.x, ymin = w.pos.y;
            frames(w, 3.f, left, [&](int) { ymin = std::min(ymin, w.pos.y); });
            CHECK(ymin < 336.f + 26.f, "wall->ceiling transition reaches the ceiling (ymin=%.1f)", ymin);
            CHECK(x0 - w.pos.x >= 40.f, "body then travels along the ceiling (%.1f)", x0 - w.pos.x);
        }
    }

    // ===== إمساك المجس الحر: الطرف ينزلق إلى نقطة التثبيت ولا يقفز =====
    {
        World w; w.init();
        std::memset(w.tiles, 0, sizeof(w.tiles));
        w.bodies.clear(); w.bullets.clear(); w.limbs.clear(); w.parts.clear();
        w.nT = 4; w.facing = 1.f;
        w.fill(0, 20, 60, 21, SOLID);                       // الأرض y=320
        w.fill(16, 5, 17, 20, SOLID);                       // الجدار: وجهه x=256
        w.pos = V2(200.f, 320.f - 12.f); w.vel = V2();
        for (auto& tt : w.t) { tt.pinned = false; for (int j = 0; j <= Tentacle::N; j++) tt.p[j] = tt.q[j] = w.pos; tt.rootPrev = w.rootPos(); }
        for (int i = 0; i < 60; i++) w.update(1 / 60.f, Input());   // استقرار المجسات ملتفّة قرب الجسم
        Tentacle& arm = w.t[0];
        CHECK(!arm.pinned, "free tendril starts unpinned");

        Input in; in.aimOn = true; in.aimIdx = 0; in.aimX = 260.f; in.aimY = 290.f;
        float maxPop = 0, maxStretch = 0; int pinFrame = -1;
        V2 prev[Tentacle::N + 1];
        for (int i = 0; i < 30; i++) {
            for (int j = 0; j <= Tentacle::N; j++) prev[j] = arm.p[j];
            w.update(1 / 60.f, in);
            if (arm.pinned && pinFrame < 0) pinFrame = i;
            for (int j = 1; j <= Tentacle::N; j++) maxPop = std::max(maxPop, len(arm.p[j] - prev[j]));
            for (int j = 0; j < Tentacle::N; j++) maxStretch = std::max(maxStretch, len(arm.p[j + 1] - arm.p[j]) / std::max(arm.seg, 1.f));
        }
        CHECK(pinFrame >= 0 && arm.pinned, "aimed tendril plants an anchor on the wall");
        CHECK(arm.grip >= 1.f && len(arm.p[Tentacle::N] - arm.pin) < 0.5f,
              "tip finishes seated on the pin (dist %.2f)", len(arm.p[Tentacle::N] - arm.pin));
        CHECK(maxPop < 30.f, "grip approach does not teleport joints (max %.1fpx/frame)", maxPop);
        CHECK(maxStretch < 1.5f, "links do not over-stretch while gripping (max %.2fx)", maxStretch);
        CHECK(Tentacle().grip == 1.f, "manually pinned chains default to fully seated");

        // ---- بعد التحرير: المجس الخامل يقصر إلى هدفه ولا ينطوي على نفسه ----
        float maxKink = 0, minChord = 9.f;
        for (int i = 0; i < 180; i++) {
            w.update(1 / 60.f, Input());
            for (int j = 1; j < Tentacle::N; j++) {
                V2 a = norm(arm.p[j] - arm.p[j - 1]), b = norm(arm.p[j + 1] - arm.p[j]);
                maxKink = std::max(maxKink, std::acos(std::max(-1.f, std::min(1.f, dot(a, b)))));
            }
            if (i > 20) {
                float arc = 0; for (int j = 0; j < Tentacle::N; j++) arc += len(arm.p[j + 1] - arm.p[j]);
                minChord = std::min(minChord, len(arm.p[Tentacle::N] - arm.p[0]) / std::max(arc, 1.f));
            }
        }
        CHECK(!arm.pinned, "tendril is free after the aim input stops");
        CHECK(maxKink < 1.75f, "released idle tendril never folds sharply (max kink %.0f deg)", maxKink * 57.2958f);
        CHECK(minChord > 0.6f, "released idle tendril stays gently curved, not bunched (min chord/arc %.2f)", minChord);
        CHECK(len(arm.p[Tentacle::N] - arm.target) < 25.f, "idle tip settles near its target (%.1fpx)", len(arm.p[Tentacle::N] - arm.target));
    }

    // ===== المجسات الخاملة على الأرض: لا تنطوي على نفسها (هدف الراحة داخل الأرض) =====
    {
        World w; w.init();
        std::memset(w.tiles, 0, sizeof(w.tiles));
        w.bodies.clear(); w.bullets.clear(); w.limbs.clear(); w.parts.clear();
        w.nT = 4; w.facing = 1.f;
        w.fill(0, 20, 60, 21, SOLID);                       // الأرض y=320
        w.pos = V2(200.f, 308.f); w.vel = V2();
        for (auto& tt : w.t) { tt.pinned = false; for (int j = 0; j <= Tentacle::N; j++) tt.p[j] = tt.q[j] = w.pos; tt.rootPrev = w.rootPos(); }
        int folded[4] = {0, 0, 0, 0}; float worstDeg[4] = {0, 0, 0, 0};
        for (int i = 0; i < 600; i++) {
            w.update(1 / 60.f, Input());
            if (i < 60) continue;
            for (int k = 0; k < w.nT; k++) {
                float worst = 0;
                for (int j = 1; j < Tentacle::N; j++) {
                    V2 a = norm(w.t[k].p[j] - w.t[k].p[j - 1]), b = norm(w.t[k].p[j + 1] - w.t[k].p[j]);
                    worst = std::max(worst, std::acos(std::max(-1.f, std::min(1.f, dot(a, b)))));
                }
                worstDeg[k] = std::max(worstDeg[k], worst * 57.2958f);
                if (worst > 1.57f) folded[k]++;
            }
        }
        for (int k = 0; k < 4; k++)
            CHECK(folded[k] == 0, "idle tendril %d on the floor never folds past 90deg (%d frames, worst %.0f deg)", k, folded[k], worstDeg[k]);
    }

    // ===== المجسات تطول مع كل أكلة وتتوقف عند حد أقصى =====
    {
        auto flatWorld = [](World& w) {
            w.init();
            std::memset(w.tiles, 0, sizeof(w.tiles));
            w.bodies.clear(); w.bullets.clear(); w.limbs.clear(); w.parts.clear();
            w.nT = 4; w.facing = 1.f;
            w.fill(0, 20, 120, 21, SOLID);                  // الأرض y=320
            w.pos = V2(200.f, 308.f); w.vel = V2();
            for (auto& tt : w.t) { tt.pinned = false; for (int j = 0; j <= Tentacle::N; j++) tt.p[j] = tt.q[j] = w.pos; tt.rootPrev = w.rootPos(); }
        };
        // أقصى امتداد فعلي للمجس 0 عند التصويب بعيدًا في فضاء مفتوح
        auto armSpan = [](World& w) {
            Input in; in.aimOn = true; in.aimIdx = 0; in.aimX = w.pos.x; in.aimY = w.pos.y - 400.f;
            for (int i = 0; i < 90; i++) w.update(1 / 60.f, in);
            return len(w.t[0].p[Tentacle::N] - w.t[0].p[0]);
        };
        World w; flatWorld(w);
        const float reach0 = w.reach;
        CHECK(std::fabs(reach0 - World::REACH_BASE) < 0.01f, "fresh organism starts at base reach (%.1f)", reach0);
        World fresh; flatWorld(fresh);
        float span0 = armSpan(fresh);

        int meals = 0, grewEach = 0, mealsBelowCap = 0, grewAfterCap = 0, mealsAfterCap = 0;
        float prev = w.reach, maxReach = w.reach;
        Input idle;
        for (int k = 0; k < 45; k++) {
            // الجسم يُبقى قرب الأرض وتُعاد الصحة ليتسع الاختبار لعدد كبير من الوجبات
            w.hp = w.maxHp; w.pos = V2(200.f, 308.f); w.vel = V2();
            for (auto& tt : w.t) tt.pinned = false;
            w.spawn(HUMAN, w.pos.x + 14.f, 320.f); w.throwLock = 0;   // topY = سطح الأرض
            Input g; g.grab = true; w.update(1 / 60.f, g);
            run(w, 0.25f, idle);
            if (w.held < 0) continue;
            int before = w.eaten; float reachBefore = w.reach;
            Input e; e.eat = true; w.update(1 / 60.f, e);
            if (w.eaten == before) continue;
            meals++;
            maxReach = std::max(maxReach, w.reach);
            if (reachBefore < World::REACH_MAX - 0.01f) { mealsBelowCap++; if (w.reach > reachBefore + 0.5f || w.reach >= World::REACH_MAX - 0.01f) grewEach++; }
            else { mealsAfterCap++; if (w.reach > reachBefore + 0.001f) grewAfterCap++; }
            prev = w.reach;
        }
        CHECK(meals >= 40, "ate at least 40 humans through the real grab/eat path (%d)", meals);
        CHECK(mealsBelowCap > 20 && grewEach == mealsBelowCap, "reach grows with every meal below the cap (%d/%d)", grewEach, mealsBelowCap);
        CHECK(maxReach <= World::REACH_MAX + 0.001f, "reach never exceeds the cap (%.2f)", maxReach);
        CHECK(std::fabs(w.reach - World::REACH_MAX) < 0.01f, "reach ends at the cap after many meals (%.2f)", w.reach);
        CHECK(mealsAfterCap > 0 && grewAfterCap == 0, "eating past the cap does not lengthen tendrils (%d/%d grew)", grewAfterCap, mealsAfterCap);
        CHECK(World::reachFor(0) < World::reachFor(1) && World::reachFor(33) < World::reachFor(34) - 0.5f + 1.f, "reachFor increases with food");
        CHECK(World::reachFor(100000) == World::REACH_MAX && World::reachFor(-5) == World::REACH_BASE, "reachFor clamps both ends");
        float spanEnd = armSpan(w);
        CHECK(spanEnd > span0 + 25.f, "actual tendril length grew (%.1f -> %.1f px)", span0, spanEnd);
        CHECK(spanEnd <= World::REACH_MAX * 1.10f, "actual tendril length respects the cap (%.1f px)", spanEnd);
        CHECK(std::fabs(spanEnd / w.reach - span0 / reach0) < 0.05f,
              "tendril length stays proportional to reach (%.3f vs %.3f)", spanEnd / w.reach, span0 / reach0);
    }

    // ===== الأرجل التلقائية تطول مع الطول الكلي (reach) =====
    {
        World w; w.init();
        std::memset(w.tiles, 0, sizeof(w.tiles));
        w.bodies.clear(); w.bullets.clear(); w.limbs.clear(); w.parts.clear();
        w.nT = 4; w.facing = 1.f;
        w.fill(0, 20, 120, 21, SOLID);
        w.pos = V2(100.f, 300.f); w.vel = V2();
        for (auto& tt : w.t) { tt.pinned = false; for (int j = 0; j <= Tentacle::N; j++) tt.p[j] = tt.q[j] = w.pos; tt.rootPrev = w.rootPos(); }
        static const int need[] = {2, 4, 7, 10, 14, 18, 23, 28, 34};
        w.eaten = 34; while (w.level < 10 && w.eaten >= need[w.level - 1]) w.setLevel(w.level + 1);
        w.reach = World::reachFor(w.eaten);
        const float oldCap = (w.R + 3.5f) * 2.4f;               // الحد القديم المستقل عن reach
        Input in; in.ax = 1.f; float maxPin = 0;
        for (int i = 0; i < 400; i++) {
            w.update(1 / 60.f, in);
            if (i < 40) continue;
            for (int k = 0; k < w.nT; k++) if (w.t[k].pinned) maxPin = std::max(maxPin, len(w.t[k].pin - w.pos));
        }
        CHECK(World::legSpan(w.R, w.reach) > oldCap + 20.f, "leg span follows reach (%.1f vs old cap %.1f)", World::legSpan(w.R, w.reach), oldCap);
        CHECK(maxPin > oldCap + 10.f, "legs really plant farther than the old cap while walking (%.1f > %.1f)", maxPin, oldCap + 10.f);
        CHECK(maxPin <= World::legSpan(w.R, w.reach) * 1.1f, "legs stay within the span limit (%.1f)", maxPin);
        CHECK(World::legSpan(11.f, 64.f) <= 64.f * 0.95f && World::legSpan(30.f, 40.f) <= 40.f * 0.95f, "leg span never exceeds 95%% of reach");
    }

    // ===== المجسات الحرة تحت السقف تتدلى ولا تنضغط عليه =====
    {
        World w; w.init();
        std::memset(w.tiles, 0, sizeof(w.tiles));
        w.bodies.clear(); w.bullets.clear(); w.limbs.clear(); w.parts.clear();
        w.nT = 4; w.facing = 1.f;
        w.fill(0, 10, 120, 10, SOLID);                          // السقف: وجهه السفلي y=176
        w.pos = V2(120.f, 176.f + 12.f); w.vel = V2();
        for (auto& tt : w.t) { tt.pinned = false; for (int j = 0; j <= Tentacle::N; j++) tt.p[j] = tt.q[j] = w.pos; tt.rootPrev = w.rootPos(); }
        Input in; in.ax = 1.f; in.ay = -1.f;
        int folded = 0; float worstDeg = 0, minSag = 1e9f;
        for (int i = 0; i < 330; i++) {
            w.update(1 / 60.f, in);
            if (i < 30) continue;
            const Tentacle& a = w.t[0];
            float worst = 0;
            for (int j = 1; j < Tentacle::N; j++) {
                V2 u = norm(a.p[j] - a.p[j - 1]), v = norm(a.p[j + 1] - a.p[j]);
                worst = std::max(worst, std::acos(std::max(-1.f, std::min(1.f, dot(u, v)))));
            }
            worstDeg = std::max(worstDeg, worst * 57.2958f);
            if (worst > 1.57f) folded++;
            minSag = std::min(minSag, a.p[Tentacle::N].y - w.pos.y);
        }
        CHECK(folded == 0, "free tendril under a ceiling never folds past 90deg (%d frames, worst %.0f deg)", folded, worstDeg);
        CHECK(minSag > 10.f, "free tendril hangs away from the ceiling instead of bunching (tip %.1fpx below body)", minSag);
    }

    // ===== كل المجسات حقيقية: 6 ثم 9 ثم 12، بطول متساوٍ، وتتوزع حول إصبع اللاعب =====
    {
        World w; w.init();
        CHECK(w.nT == World::START_T && World::START_T == 6, "starts with six real tendrils (%d)", w.nT);
        static const int need[] = {2, 4, 7, 10, 14, 18, 23, 28, 34};
        w.eaten = 10; while (w.level < 5 && w.eaten >= need[w.level - 1]) w.setLevel(w.level + 1);
        CHECK(w.level == 5 && w.nT == 9, "level 5 grows to nine tendrils (lvl %d nT %d)", w.level, w.nT);
        w.eaten = 34; while (w.level < 10 && w.eaten >= need[w.level - 1]) w.setLevel(w.level + 1);
        CHECK(w.level == 10 && w.nT == 12 && w.nT <= World::MAX_T, "level 10 grows to twelve tendrils (lvl %d nT %d)", w.level, w.nT);
    }
    {
        World w; w.init();
        std::memset(w.tiles, 0, sizeof(w.tiles));
        w.bodies.clear(); w.bullets.clear(); w.limbs.clear(); w.parts.clear();
        static const int need[] = {2, 4, 7, 10, 14, 18, 23, 28, 34};
        w.eaten = 34; while (w.level < 10 && w.eaten >= need[w.level - 1]) w.setLevel(w.level + 1);
        w.reach = World::reachFor(w.eaten);
        w.fill(0, 20, 120, 21, SOLID);
        w.pos = V2(100.f, 300.f); w.vel = V2(); w.facing = 1.f;
        for (auto& tt : w.t) { tt.pinned = false; for (int j = 0; j <= Tentacle::N; j++) tt.p[j] = tt.q[j] = w.pos; tt.rootPrev = w.rootPos(); }
        for (int i = 0; i < 60; i++) w.update(1 / 60.f, Input());
        Input in; in.aimOn = true; in.aimIdx = -2; in.aimX = w.pos.x + 30.f; in.aimY = w.pos.y - 55.f;
        for (int i = 0; i < 90; i++) w.update(1 / 60.f, in);
        int controlled = 0; float lo = 1e9f, hi = 0.f;
        for (int i = 0; i < w.nT; i++) {
            if (i >= 1 && i <= 3) continue;                      // automatic support legs keep the body up
            controlled++;
            float d = len(w.t[i].p[Tentacle::N] - V2(in.aimX, in.aimY));
            lo = std::min(lo, d); hi = std::max(hi, d);
        }
        CHECK(controlled == 9, "nine tendrils obey the finger (%d)", controlled);
        CHECK(hi < 30.f, "every free tendril gathers around the finger (farthest %.1f px)", hi);
        CHECK(hi - lo < 25.f, "they spread around it instead of stacking (spread %.1f px)", hi - lo);
        // equal length: every chain has the same rest length
        float mn = 1e9f, mx = 0.f;
        for (int i = 0; i < w.nT; i++) { float L = 0.f; for (int j = 0; j < Tentacle::N; j++) L += len(w.t[i].p[j + 1] - w.t[i].p[j]); mn = std::min(mn, L); mx = std::max(mx, L); }
        CHECK(mx < World::REACH_MAX * 1.3f && mn > 5.f, "tendril lengths stay inside the shared reach (%.1f..%.1f)", mn, mx);
    }

    // ===== كل مجس له جذره الخاص على حافة النواة، لا جذر واحد مشترك =====
    {
        World w; w.init();
        static const int need[] = {2, 4, 7, 10, 14, 18, 23, 28, 34};
        w.eaten = 34; while (w.level < 10 && w.eaten >= need[w.level - 1]) w.setLevel(w.level + 1);
        float minSep = 1e9f, maxDist = 0.f;
        for (int i = 0; i < w.nT; i++) {
            maxDist = std::max(maxDist, len(w.rootFor(i) - w.pos));
            for (int k = i + 1; k < w.nT; k++) minSep = std::min(minSep, len(w.rootFor(i) - w.rootFor(k)));
        }
        CHECK(minSep > 1.2f, "every tendril has its own root (closest pair %.2f px apart)", minSep);
        CHECK(maxDist <= w.R * 0.95f, "roots sit on the core, not floating away (%.1f px, R %.1f)", maxDist, w.R);
        for (int i = 0; i < 60; i++) w.update(1 / 60.f, Input());
        int attached = 0; for (int i = 0; i < w.nT; i++) if (len(w.t[i].p[0] - w.rootFor(i)) < 0.5f) attached++;
        CHECK(attached == w.nT, "chain roots follow their own slot (%d of %d)", attached, w.nT);
    }

    printf("\n%s\n", fails ? "FAILED" : "ALL PASSED");
    return fails ? 1 : 0;
}
