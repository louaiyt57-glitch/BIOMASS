// BIOMASS - لعبة وحش المختبر: المنطق والفيزياء (بدون أي اعتماد على مكتبة رسم)
// كل الحركة قائمة على الفيزياء: أرجل-نوابض، مجسات Verlet، أجسام صلبة، انفجارات.
#pragma once
#include <vector>
#include <cmath>
#include <cstdint>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <string>
#include "level.h"

namespace bm {


struct V2 {
    float x = 0, y = 0;
    V2() {}
    V2(float a, float b) : x(a), y(b) {}
    V2 operator+(V2 o) const { return {x + o.x, y + o.y}; }
    V2 operator-(V2 o) const { return {x - o.x, y - o.y}; }
    V2 operator*(float s) const { return {x * s, y * s}; }
    V2& operator+=(V2 o) { x += o.x; y += o.y; return *this; }
    V2& operator-=(V2 o) { x -= o.x; y -= o.y; return *this; }
    V2& operator*=(float s) { x *= s; y *= s; return *this; }
};
inline float dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
inline float len(V2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
inline V2 norm(V2 a) { float l = len(a); return l > 1e-5f ? a * (1.f / l) : V2(0, 0); }
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

constexpr int TILE = 16, MAPW = 300, MAPH = 129;
enum : uint8_t { AIR = 0, SOLID = 1, BREAK = 2, DOOR = 3 };   // DOOR: باب مغلق (صلب)

struct Rng {
    uint32_t s = 20261206u;
    float f() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.f; }
    float r(float a, float b) { return a + (b - a) * f(); }
};

struct Input {
    bool atk = false;
    float ax = 0, ay = 0;                       // عصا التحكم (مستمر)
    bool jump = false, grab = false, eat = false;  // ضغطة هذا الإطار
    bool ab1 = false, ab2 = false, ab3 = false, morph = false;
    bool aimOn = false; float aimX = 0, aimY = 0; int aimIdx = -1;   // لمس العالم: -2 كل المجسات الحرة، >=0 مجس محدد
};

enum Kind { HUMAN, SOLDIER, HEAVY, DRONE, SPIDER, EXPERIMENT, MUTANT, EYE, CONTAIN, ELITE, BARREL, KIND_COUNT };
constexpr Kind GUARD = SOLDIER;
enum BState { B_IDLE, B_FLEE, B_HELD, B_THROWN, B_DEAD };

// أحداث صوتية: يملؤها منطق اللعبة، ويستهلكها مشغل الصوت في الواجهة
enum Sfx { SFX_JUMP, SFX_THROW, SFX_HIT, SFX_HURT, SFX_EXPLODE, SFX_EAT,
           SFX_LEVELUP, SFX_BOSS_DOWN, SFX_DEATH, SFX_WIN, SFX_SHOOT, SFX_LAND, SFX_COUNT };
static const char* const SFX_FILE[SFX_COUNT] = {
    "jump.wav", "throw.wav", "hit.wav", "hurt.wav", "explode.wav", "eat.wav",
    "levelup.wav", "bossdown.wav", "death.wav", "win.wav", "shoot.wav", "land.wav"};

// التقدم المحفوظ بين الجولات: أفضل النتائج فقط، لا حالة الجولة
struct SaveData {
    int version = 2;
    int bestLevel = 1, bestEaten = 0, bestBosses = 0, bestFloor = 0;
    int runs = 0, wins = 0, deaths = 0;
    int unlockedForms = 0; // bit 0: EXPERIMENT, bit 1: MUTANT, bit 2: EYE OVERLORD
    double bestTime = 0;   // أسرع هروب من المختبر (ثوان)

    std::string toString() const {
        char b[320];
        std::snprintf(b, sizeof b,
                      "version=%d\nbestLevel=%d\nbestEaten=%d\nbestBosses=%d\nbestFloor=%d\nruns=%d\nwins=%d\ndeaths=%d\nunlockedForms=%d\nbestTime=%.2f\n",
                      version, bestLevel, bestEaten, bestBosses, bestFloor, runs, wins, deaths, unlockedForms, bestTime);
        return std::string(b);
    }
    // تسامح كامل مع ملف تالف: يتجاهل السطور غير المفهومة ويقص القيم
    bool parse(const std::string& src) {
        SaveData d;
        size_t i = 0;
        while (i < src.size()) {
            size_t e = src.find('\n', i); if (e == std::string::npos) e = src.size();
            std::string line = src.substr(i, e - i); i = e + 1;
            size_t eq = line.find('='); if (eq == std::string::npos) continue;
            std::string k = line.substr(0, eq), v = line.substr(eq + 1);
            int n = (int)std::strtol(v.c_str(), nullptr, 10);
            if (k == "version") d.version = n;
            else if (k == "bestLevel") d.bestLevel = n;
            else if (k == "bestEaten") d.bestEaten = n;
            else if (k == "bestBosses") d.bestBosses = n;
            else if (k == "bestFloor") d.bestFloor = n;
            else if (k == "runs") d.runs = n;
            else if (k == "wins") d.wins = n;
            else if (k == "deaths") d.deaths = n;
            else if (k == "unlockedForms") d.unlockedForms = n;
            else if (k == "bestTime") d.bestTime = std::atof(v.c_str());
        }
        d.version = 2;
        d.unlockedForms = d.unlockedForms < 0 ? 0 : (d.unlockedForms > 7 ? 7 : d.unlockedForms);
        d.bestLevel = d.bestLevel < 1 ? 1 : (d.bestLevel > 10 ? 10 : d.bestLevel);
        d.bestBosses = d.bestBosses < 0 ? 0 : (d.bestBosses > 3 ? 3 : d.bestBosses);
        d.bestFloor = d.bestFloor < 0 ? 0 : (d.bestFloor > 3 ? 3 : d.bestFloor);
        if (d.bestEaten < 0) d.bestEaten = 0;
        if (!(d.bestTime >= 0) || d.bestTime > 86400.0) d.bestTime = 0;
        if (d.runs < 0) d.runs = 0;
        if (d.wins < 0) d.wins = 0;
        if (d.deaths < 0) d.deaths = 0;
        if (d.wins > d.runs) d.wins = d.runs;
        if (d.deaths > d.runs) d.deaths = d.runs;
        *this = d;
        return true;
    }
};

struct KindInfo { float r, hp, rest, armor; bool flying, boss; int edible; float sight, melee; };
static const KindInfo KI[KIND_COUNT] = {
    /*HUMAN*/      {5, 18, .25f, 1.0f, false, false, 1, 150, 0},
    /*SOLDIER*/    {6, 40, .20f, 1.0f, false, false, 1, 230, 0},
    /*HEAVY*/      {9, 95, .15f, 0.75f, false, false, 2, 250, 0},
    /*DRONE*/      {6, 14, .30f, 1.0f, true, false, 0, 240, 0},
    /*SPIDER*/     {8, 32, .20f, 0.9f, false, false, 0, 220, 7},
    /*EXPERIMENT*/ {7, 30, .25f, 1.0f, false, false, 2, 260, 8},
    /*MUTANT*/     {22, 380, .10f, 0.4f, false, true, 5, 280, 22},
    /*EYE*/        {10, 45, .30f, 1.0f, true, false, 2, 240, 0},
    /*CONTAIN*/    {18, 520, .10f, 0.4f, true, true, 5, 340, 0},
    /*ELITE*/      {13, 650, .05f, 0.35f, false, true, 3, 340, 17},
    /*BARREL*/     {7, 12, .45f, 1.0f, false, false, 0, 0, 0}};
inline const KindInfo& info(Kind k) { return KI[k]; }
static const char* const KIND_NAME[KIND_COUNT] = {"Scientist", "Soldier", "Heavy Guard", "Drone", "Spider Bot", "Experiment", "MUTANT", "Flying Eye", "EYE OVERLORD", "EXPERIMENT PRIME", "Barrel"};

enum { P_HEAD = 1, P_ARM_B = 2, P_ARM_F = 4, P_LEG_B = 8, P_LEG_F = 16 };
// تقسيم كل رسم إلى أجزاء: نسبة الرأس، الأرجل، الذراع الخلفي، الذراع الأمامي (0 = لا يوجد)
struct PartInfo { float hf, lf, ab, af; };
static const PartInfo PINFO[KIND_COUNT] = {
    /*HUMAN*/ {.32f, .36f, .22f, .30f}, /*SOLDIER*/ {.30f, .35f, .22f, .30f}, /*HEAVY*/ {.26f, .33f, .22f, .30f},
    /*DRONE*/ {0, 0, .25f, .25f}, /*SPIDER*/ {0, .5f, 0, 0}, /*EXPERIMENT*/ {.2f, .38f, .22f, .22f},
    /*MUTANT*/ {.3f, .3f, .25f, .3f}, /*EYE*/ {0, 0, .3f, .3f}, /*CONTAIN*/ {0, 0, .3f, .3f},
    /*ELITE*/ {.2f, .38f, .22f, .22f}, /*BARREL*/ {0, 0, 0, 0}};

struct Limb { V2 p, v; float a = 0, av = 0, face = 1, age = 0; Kind kind = HUMAN; uint8_t part = 0; };

struct Body {
    Kind kind = HUMAN;
    V2 pos, vel, home;
    float r = 5, hp = 20, maxHp = 20, angle = 0, angVel = 0, stun = 0, shootT = 1, dirx = 1, rest = 0.25f;
    float grounded = 0, wander = 0, still = 0, face = 1;
    float t1 = 0, t2 = 0, contact = 0, hitCd = 0, flash = 0;
    int shots = 0, phase = 0; uint8_t lost = 0; int room = -1;
    BState st = B_IDLE;
    bool alive = true;
};

struct Tentacle {
    static constexpr int N = 10;
    V2 p[N + 1], q[N + 1];
    bool pinned = false;
    V2 pin, pinNormal;
    V2 rootPrev;
    float cd = 0;
    V2 target;
    float seg = 0, age = 0, fade = 1;
    // Tunable articulated-chain parameters; each tentacle keeps its own response.
    float damping = 0.97f, stretchLimit = 1.25f, bendSmoothing = 0.40f;
    float phase = 0.f; // independent undulation phase for this appendage
    // Grip approach: when an anchor is planted the tip glides from where it was
    // to the pin over GRIP_TIME instead of teleporting there in one frame.
    // grip == 1 means fully seated (also the default for manually pinned chains).
    V2 tipFrom;
    float grip = 1.f;
    static constexpr float GRIP_TIME = 0.14f;
    V2 gripTip() const {
        float u = grip < 0.f ? 0.f : (grip > 1.f ? 1.f : grip);
        u = u * u * (3.f - 2.f * u);
        return tipFrom + (pin - tipFrom) * u;
    }
};
struct Particle { V2 p, v; float life, max; uint8_t kind; };   // kind 0 دم/سائل، 1 شرر، 2 دخان
struct Bullet { V2 p, v; float life; float dmg = 6; };

struct World {
    uint8_t tiles[MAPH][MAPW];
    bool roomLocked[NROOMS], roomCleared[NROOMS]; float roomT[NROOMS]; int roomN[NROOMS]; int curRoom = -1;
    // الوحش
    V2 pos, vel;
    float R = 9, hp = 100, maxHp = 100, reach = 56, facing = 1;
    int level = 1, eaten = 0;
    static constexpr int MAX_T = 12;                 // all tendrils are real and player-controllable
    static constexpr int START_T = 6;
    Tentacle t[MAX_T];
    int nT = START_T;
    int held = -1, heldArm = -1, manualIdx = -1;
    bool aimOn = false; V2 aim;
    float cdDash = 0, cdShock = 0, cdRage = 0, rageT = 0;
    float maxDash = 3, maxShock = 6, maxRage = 14, rageDur = 5;
    float noPin = 0, throwLock = 0, hurt = 0, levelFlash = 0;
    int pinsCount = 0;
    bool onGround = false;
    float landSquash = 0, stepPhase = 0, airTime = 0;   // لرسم الحركة
    float dashT = 0; int bossesDown = 0;
    // ---------- التحوّل إلى الزعماء (يُفتح بقتل الزعيم) ----------
    // 0 الوحش الأساسي، 1 الحارس النخبة (نحيف سريع)، 2 المتحوّل (عضلات)، 3 وحدة الاحتواء (عملاق مدرّع)
    int unlocked = 0, morph = 0; float beamT = 0, hasteT = 0, morphFlash = 0, spinT = 0, spinAng = 0; V2 beamDir = V2(1, 0);
    static constexpr float M_R[4] = {0, 10.f, 17.f, 12.f};          // نصف قطر شكل الزعيم
    static constexpr float M_SPEED[4] = {1.f, 1.35f, 0.95f, 0.7f};
    static constexpr float M_POWER[4] = {1.f, 0.9f, 1.6f, 1.3f};
    static constexpr float M_TAKE[4] = {1.f, 1.2f, 0.8f, 0.45f};     // الضرر المستلم
    static constexpr float M_MELEE[4] = {1.f, 1.0f, 1.8f, 1.4f};
    static constexpr float M_ATKCD[4] = {1.f, 0.6f, 1.15f, 1.35f};
    static constexpr float M_DASHSP[4] = {420.f, 580.f, 500.f, 340.f};
    static constexpr float M_DASHCD[4] = {3.f, 1.4f, 2.4f, 3.5f};
    static constexpr float M_DASHDMG[4] = {1.f, 1.2f, 2.2f, 1.7f};
    static constexpr float M_CD2[4] = {6.f, 3.5f, 5.f, 8.f};
    static constexpr float M_CD3[4] = {14.f, 11.f, 14.f, 16.f};
    float takeMul() const { return M_TAKE[morph] * (spinT > 0 ? 0.3f : 1.f); }
    float baseR() const { return 11 + (level - 1) * 0.7f; }
    float formR() const { return morph ? M_R[morph] * (1.f + (level - 1) * 0.04f) : baseR(); }
    // Low biomass health visibly contracts the creature; feeding restores its mass.
    float vitalityScale() const { return 0.78f + 0.22f * clampf(maxHp > 0 ? hp / maxHp : 0.f, 0.f, 1.f); }
    void setMorph(int m) {
        if (m < 0 || m > 3 || (m > 0 && !(unlocked & (1 << (m - 1))))) return;
        if (held >= 0 && held < (int)bodies.size()) { bodies[held].st = B_THROWN; } held = -1; heldArm = -1; spinT = 0;
        morph = m; R = formR(); morphFlash = 0.8f; burst(pos, 30, 150, 0, 0.8f); shake = std::max(shake, 6.f); emit(SFX_LEVELUP);
        static const char* const nm[4] = {"MONSTER", "EXPERIMENT FORM (slim): 1 blink 2 blade-storm 3 haste", "MUTANT FORM (muscle): 1 charge 2 mega-slam 3 rage", "EYE FORM (flying): jump = fly, 1 dash 2 SPIN-BLADES 3 overload"};
        msg = nm[m]; msgT = 2.f;
    }
    void cycleMorph() {
        if (!unlocked) return;
        for (int k = 1; k <= 4; k++) { int m = (morph + k) % 4; if (m == 0 || (unlocked & (1 << (m - 1)))) { setMorph(m); return; } }
    }
    float cdAtk = 0, atkT = 0; V2 atkDir = V2(1, 0);
    // العالم
    std::vector<Body> bodies;
    std::vector<Bullet> bullets;
    std::vector<Limb> limbs;
    std::vector<Particle> parts;
    int state = 0;  // 0 لعب، 1 موت، 2 فوز
    float shake = 0, time = 0;
    std::string msg; float msgT = 0;
    Rng rng;
    // صوت: طابور أحداث يستهلكه مشغل الواجهة (المنطق لا يعتمد على raylib)
    std::vector<uint8_t> sfxq;
    void emit(Sfx s) { if (sfxq.size() < 64) sfxq.push_back((uint8_t)s); }
    int shotsFired = 0;   // عدّاد فعلي للرصاصات (إحصاء/اختبارات)
    // تقدم محفوظ + علم بأن الجولة الحالية سُجلت
    SaveData save; bool saveDirty = false, runRecorded = false;
    bool saveDirtyNow() { bool d = saveDirty; saveDirty = false; return d; }
    int floorAt(float y) const {      // المنطقة (0 بحث، 1 مفاعل، 2 حيوي، 3 احتواء عميق) حسب العمق
        int ty = (int)std::floor(y / TILE);
        return ty < 32 ? 0 : ty < 64 ? 1 : ty < 97 ? 2 : 3;
    }
    int currentFloor() const { return floorAt(pos.y); }

    // ---------- خريطة ----------
    bool solidAt(int tx, int ty) const {
        if (tx < 0 || tx >= MAPW || ty < 0 || ty >= MAPH) return true;
        return tiles[ty][tx] != AIR;
    }
    bool solidPx(V2 p) const { return solidAt((int)std::floor(p.x / TILE), (int)std::floor(p.y / TILE)); }
    void fill(int x0, int y0, int x1, int y1, uint8_t v) {
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
            if (x >= 0 && x < MAPW && y >= 0 && y < MAPH) tiles[y][x] = v;
    }
    void spawn(Kind k, float x, float topY) {
        const KindInfo& K = info(k);
        Body b; b.kind = k; b.pos = V2(x, topY);
        b.r = K.r; b.hp = b.maxHp = K.hp; b.rest = K.rest;
        b.shootT = rng.r(0.5f, 1.8f); b.t1 = rng.r(0.5f, 2.5f);
        b.dirx = b.face = rng.f() < 0.5f ? -1.f : 1.f;
        if (K.flying) {          // الطائرات: topY هو مركز الارتفاع
            if (!solidPx(b.pos)) { b.home = b.pos; bodies.push_back(b); }
            return;
        }
        b.pos.y -= b.r + 0.5f;
        // ابحث عن مكان حر فوق أرض صلبة (لا داخل جدار ولا في الهواء)
        bool ok = false;
        for (int q = 0; q < 24 && !ok; q++) {
            float off = ((q + 1) / 2) * 8.f * ((q & 1) ? 1.f : -1.f); if (q == 0) off = 0;
            V2 p(b.pos.x + off, b.pos.y);
            bool free = !solidPx(p) && !solidPx(p + V2(b.r, 0)) && !solidPx(p - V2(b.r, 0)) && !solidPx(p - V2(0, b.r));
            bool ground = solidPx(p + V2(0, b.r + 2.f));
            if (free && ground) { b.pos = p; ok = true; }
        }
        if (ok) { b.home = b.pos; bodies.push_back(b); }
    }
    void showMsg(const char* m, float t = 2.5f) { msg = m; msgT = t; }

    void init() {
        std::memset(tiles, 0, sizeof(tiles));
        bodies.clear(); bullets.clear(); parts.clear(); limbs.clear();
        // الخريطة من خطة المستوى (RLE): 0 هواء، 1 صلب، 2 سدّ سري قابل للتفجير
        { int i = 0; for (int k = 0; k < NRLE; k++) { int n = LEVEL_RLE[k] >> 2, v = LEVEL_RLE[k] & 3; for (int q = 0; q < n && i < MAPW * MAPH; q++, i++) tiles[i / MAPW][i % MAPW] = (uint8_t)v; } }
        for (int i = 0; i < NROOMS; i++) { roomLocked[i] = false; roomCleared[i] = ROOMS[i].type != 'C' && ROOMS[i].type != 'B'; roomT[i] = 0; roomN[i] = 0; }
        for (int i = 0; i < NSPAWNS; i++) {
            const SpawnDef& s = SPAWNS[i]; size_t n0 = bodies.size();
            float x = s.x * (float)TILE + 8.f;
            if (s.up > 0) spawn((Kind)s.kind, x, (s.y - 1) * (float)TILE - s.up); else spawn((Kind)s.kind, x, s.y * (float)TILE);
            if (bodies.size() > n0) bodies.back().room = s.room;
        }
        pos = V2(5 * (float)TILE, 29 * (float)TILE - 20.f); vel = V2();
        R = 11; hp = maxHp = 100; reach = 64; nT = START_T; level = 1; eaten = 0; held = -1; heldArm = -1; manualIdx = -1; aimOn = false; facing = 1;
        unlocked = save.unlockedForms & 7; morph = 0; beamT = hasteT = morphFlash = 0; cdDash = cdShock = cdRage = rageT = 0; noPin = throwLock = hurt = levelFlash = dashT = 0;
        state = 0; shake = 0; time = 0; msgT = 0; bossesDown = 0;
        sfxq.clear(); runRecorded = false; saveDirty = false; shotsFired = 0;
        for (int i = 0; i < MAX_T; i++) {
            Tentacle& tt = t[i];
            tt.pinned = false; tt.cd = 0; tt.seg = 0; tt.phase = 0.f;
            // Slightly different physical response per appendage keeps the
            // creature from moving like six copies of the same spring.
            tt.damping = 0.955f + 0.006f * (i % 6);
            tt.stretchLimit = 1.22f + 0.015f * (i % 3);
            tt.bendSmoothing = 0.32f + 0.025f * (i % 4);
            tt.age = 0.f; tt.fade = 1.f;
            tt.pin = pos; tt.pinNormal = V2(0, -1); tt.target = pos;
            tt.rootPrev = rootFor(i);
            for (int j = 0; j <= Tentacle::N; j++) tt.p[j] = tt.q[j] = pos;
        }
        showMsg("ESCAPE! Fight through the lab - go deeper, find the exit", 4.5f);
    }

    // ---------- هندسة ----------
    // اصطدام دائرة بالبلاط، يرجع أقصى سرعة صدم ويعدّل pos/vel
    float collideCircle(V2& p, V2& v, float r, float rest, V2* nOut = nullptr, bool* ground = nullptr) {
        float impact = 0; V2 nsum;
        for (int it = 0; it < 2; it++) {
            int x0 = (int)std::floor((p.x - r) / TILE), x1 = (int)std::floor((p.x + r) / TILE);
            int y0 = (int)std::floor((p.y - r) / TILE), y1 = (int)std::floor((p.y + r) / TILE);
            for (int ty = y0; ty <= y1; ty++) for (int tx = x0; tx <= x1; tx++) {
                if (!solidAt(tx, ty)) continue;
                float rx0 = tx * (float)TILE, ry0 = ty * (float)TILE;
                float cx = clampf(p.x, rx0, rx0 + TILE), cy = clampf(p.y, ry0, ry0 + TILE);
                V2 d(p.x - cx, p.y - cy); float dl = len(d);
                if (dl >= r) continue;
                V2 n;
                if (dl < 1e-4f) {   // المركز داخل البلاطة: ادفع للأقرب
                    float l = p.x - rx0, rr = rx0 + TILE - p.x, u = p.y - ry0, dn = ry0 + TILE - p.y;
                    if (solidAt(tx - 1, ty)) l += 1000.f;
                    if (solidAt(tx + 1, ty)) rr += 1000.f;
                    if (solidAt(tx, ty - 1)) u += 1000.f;
                    if (solidAt(tx, ty + 1)) dn += 1000.f;
                    float m = std::min(std::min(l, rr), std::min(u, dn));
                    n = (m == l) ? V2(-1, 0) : (m == rr) ? V2(1, 0) : (m == u) ? V2(0, -1) : V2(0, 1);
                    dl = -std::min(m, 40.f);
                } else n = d * (1.f / dl);
                p += n * (r - dl);
                float vn = dot(v, n);
                if (vn < 0) {
                    impact = std::max(impact, -vn);
                    v -= n * ((1.f + rest) * vn);
                    v -= V2(-n.y, n.x) * (dot(v, V2(-n.y, n.x)) * 0.02f);  // احتكاك خفيف
                }
                nsum += n;
                if (ground && n.y < -0.5f) *ground = true;
            }
        }
        if (nOut) *nOut = nsum;
        return impact;
    }
    // حركة مع خطوات فرعية كي لا تخترق الأجسام السريعة الجدران
    float moveCircle(V2& p, V2& v, float r, float rest, float dt, V2* nOut, bool* ground) {
        int steps = (int)clampf(std::ceil(len(v) * dt / (r * 0.5f)), 1.f, 8.f);
        float imp = 0; V2 nsum; bool gr = false;
        for (int s = 0; s < steps; s++) {
            p += v * (dt / steps);
            V2 n; bool g2 = false;
            imp = std::max(imp, collideCircle(p, v, r, rest, &n, &g2));
            nsum += n; gr = gr || g2;
        }
        if (nOut) *nOut = nsum; if (ground) *ground = gr;
        return imp;
    }
    // شعاع: يرجع true ونقطة الاصطدام
    bool raycast(V2 a, V2 dir, float maxD, V2& hit) const {
        V2 d = norm(dir);
        for (float s = 2; s <= maxD; s += 2) {
            V2 p = a + d * s;
            if (solidPx(p)) {
                float lo = s - 2, hi = s;
                for (int k = 0; k < 4; k++) { float m = (lo + hi) * 0.5f; if (solidPx(a + d * m)) hi = m; else lo = m; }
                hit = a + d * hi; return true;
            }
        }
        return false;
    }
    bool lineClear(V2 a, V2 b) const {
        V2 d = b - a; float l = len(d);
        for (float s = 4; s < l; s += 4) if (solidPx(a + d * (s / l))) return false;
        return true;
    }

    void burst(V2 p, int n, float sp, uint8_t kind, float life = 0.7f) {
        for (int i = 0; i < n; i++) {
            float a = rng.r(0, 6.2831f), s = rng.r(0.2f, 1.f) * sp;
            parts.push_back({p, V2(std::cos(a) * s, std::sin(a) * s - sp * 0.2f), life * rng.r(0.6f, 1.f), life, kind});
        }
    }

    void explode(V2 c, float radius, float power, float dmg) {
        burst(c, 40, 160, 1, 0.6f); burst(c, 18, 60, 2, 1.2f);
        shake = std::max(shake, 9.f);
        emit(SFX_EXPLODE);
        int x0 = (int)((c.x - radius) / TILE), x1 = (int)((c.x + radius) / TILE);
        int y0 = (int)((c.y - radius) / TILE), y1 = (int)((c.y + radius) / TILE);
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
            if (x >= 0 && x < MAPW && y >= 0 && y < MAPH && tiles[y][x] == BREAK) {
                V2 tc(x * TILE + 8.f, y * TILE + 8.f);
                if (len(tc - c) < radius + 6) { tiles[y][x] = AIR; burst(tc, 3, 90, 1, 0.5f); }
            }
        for (auto& b : bodies) {
            if (!b.alive) continue;
            V2 d = b.pos - c; float l = len(d);
            if (l < radius) {
                float f = 1.f - l / radius;
                V2 n = l > 1e-3f ? d * (1.f / l) : V2(0, -1);
                b.vel += n * (power * f) + V2(0, -power * 0.25f * f);
                if (b.kind == BARREL) b.hp -= dmg * f; else damageBody(b, dmg * f, n, power * f * 1.1f);
                if (b.alive && b.st != B_HELD && b.st != B_DEAD) b.st = B_THROWN;
                b.angVel = rng.r(-12, 12);
            }
        }
        V2 d = pos - c; float l = len(d);
        if (l < radius) {
            float f = 1.f - l / radius;
            vel += norm(d) * (power * 0.6f * f);
            hp -= dmg * 0.4f * f * takeMul(); hurt = 0.25f;
        }
    }

    int bossFormBit(Kind k) const {
        // لا تُفتح الهيئة عند القتل؛ يلزم استهلاك بقايا الزعيم أولاً.
        if (k == ELITE) return 1;
        if (k == MUTANT) return 2;
        if (k == CONTAIN) return 4;
        return 0;
    }
    void killBody(Body& b) {
        if (b.kind == BARREL) { b.alive = false; explode(b.pos, 62, 340, 38); return; }
        if (b.st != B_DEAD) {
            b.st = B_DEAD; burst(b.pos, info(b.kind).boss ? 40 : 10, info(b.kind).boss ? 140 : 90, 0, 0.8f);
            if (info(b.kind).boss) {
                bossesDown++; emit(SFX_BOSS_DOWN); shake = 12;
                msg = std::string(KIND_NAME[b.kind]) + " DEFEATED! Approach the biomass and EAT to assimilate its form.";
                msgT = 4.f;
            }
        }
        if (&b == (held >= 0 && held < (int)bodies.size() ? &bodies[held] : nullptr)) held = -1;
    }
    // فصل جزء من الجسم (رأس/ذراع/ساق) حسب قوة الضربة: الخفيفة تفصل ذراعاً، المتوسطة ساقاً، القوية رأساً
    void detach(Body& b, V2 dir, float force, int n = 1) {
        if (b.kind == BARREL) return;
        const PartInfo& P = PINFO[b.kind];
        uint8_t avail = 0;
        if (P.hf > 0 && !info(b.kind).boss) avail |= P_HEAD;
        if (P.ab > 0) avail |= P_ARM_B;
        if (P.af > 0) avail |= P_ARM_F;
        if (P.lf > 0) avail |= P_LEG_B | P_LEG_F;
        for (int k = 0; k < n; k++) {
            uint8_t rem = avail & ~b.lost; if (!rem) break;
            int bits[5], m = 0; float w[5], tot = 0;
            for (int bit : {P_HEAD, P_ARM_B, P_ARM_F, P_LEG_B, P_LEG_F}) if (rem & bit) {
                float wt = (bit == P_HEAD) ? (force < 240 ? 0.25f : (force < 320 ? 1.6f : 3.f))
                         : (bit == P_ARM_B || bit == P_ARM_F) ? (force < 200 ? 4.f : 2.f)
                         : (force < 150 ? 0.8f : 3.f);
                bits[m] = bit; w[m] = wt; tot += wt; m++;
            }
            float r = rng.f() * tot; int pick = bits[m - 1];
            for (int q = 0; q < m; q++) { r -= w[q]; if (r <= 0) { pick = bits[q]; break; } }
            b.lost |= pick;
            Limb l; l.kind = b.kind; l.part = (uint8_t)pick; l.face = b.face;
            V2 off = pick == P_HEAD ? V2(0, -b.r * 0.9f) : (pick == P_ARM_B ? V2(-b.r * 0.6f, -b.r * 0.2f) : (pick == P_ARM_F ? V2(b.r * 0.6f, -b.r * 0.2f) : (pick == P_LEG_B ? V2(-b.r * 0.4f, b.r * 0.7f) : V2(b.r * 0.4f, b.r * 0.7f))));
            off.x *= b.face;
            l.p = b.pos + off; l.v = b.vel * 0.5f + dir * (force * 0.6f) + V2(rng.r(-40, 40), rng.r(-90, -20));
            l.a = b.angle; l.av = rng.r(-14, 14);
            if (limbs.size() > 160) limbs.erase(limbs.begin());
            limbs.push_back(l);
            burst(l.p, 7, 110, 0, 0.7f);
            if (pick == P_HEAD && b.hp > 0) { b.hp = 0; if (b.alive) killBody(b); }
        }
    }
    void damageBody(Body& b, float d, V2 dir = V2(0, -1), float force = 0.f) {
        b.hp -= d * info(b.kind).armor; b.flash = 0.12f;
        bool bossOk = !info(b.kind).boss || b.hp <= b.maxHp * 0.5f;
        if (force >= 140.f && b.alive && b.kind != BARREL && bossOk && rng.f() < clampf((force - 120.f) / 200.f, 0.f, 1.f))
            detach(b, dir, force, force > 330.f ? 2 : 1);
        if (b.hp <= 0 && b.alive) {
            bool was = b.st != B_DEAD;
            killBody(b);
            if (force >= 100.f && b.kind != BARREL && was && bossOk) detach(b, dir, force, force > 300.f ? 2 : 1);
        }
    }

    void setLevel(int lv) {
        level = lv;
        emit(SFX_LEVELUP);
        reach = reachFor(eaten); maxHp += 25; hp = maxHp; R = formR();
        levelFlash = 1.5f;
        int want = lv >= 10 ? MAX_T : (lv >= 5 ? 9 : START_T);
        for (; nT < want; nT++) { t[nT].pinned = false; t[nT].cd = 0; for (int j = 0; j <= Tentacle::N; j++) t[nT].p[j] = t[nT].q[j] = pos; }
        if (lv == 5 || lv == 10) {      // تطور الشكل
            levelFlash = 2.5f; shake = 12; burst(pos, 50, 190, 0, 1.0f); burst(pos, 30, 150, 1, 0.7f);
            showMsg(lv == 5 ? "EVOLUTION! Form II - three more tentacles grow" : "FINAL EVOLUTION! Form III - the apex predator", 3.5f);
        }
        else if (lv == 2) showMsg("LEVEL 2! Dash unlocked");
        else if (lv == 3) showMsg("LEVEL 3! Shockwave unlocked");
        else if (lv == 4) showMsg("LEVEL 4! Rage unlocked");
        else showMsg("EVOLVED! Longer tentacles, stronger body");
    }
    // الزعماء لا يُحملون إلا بعد إنهاكهم (صحتهم <= 30%)
    bool canGrab(const Body& b) const { return b.alive && b.st != B_HELD && (!info(b.kind).boss || b.hp <= b.maxHp * 0.3f); }
    bool has(int ab) const { return morph > 0 || level >= ab + 1; }   // 1:dash 2:shock 3:rage

    float power() const { return (330.f + level * 22.f) * (rageT > 0 ? 1.6f : 1.f) * M_POWER[morph]; }
    // Tendril reach grows with every point of food eaten and stops at REACH_MAX.
    // 64 + 1.35 * 34 points (the last level threshold) reaches the cap exactly.
    static constexpr float REACH_BASE = 64.f, REACH_MAX = 110.f, REACH_PER_FOOD = 1.35f;
    static float reachFor(int foodEaten) {
        float r = REACH_BASE + REACH_PER_FOOD * (float)(foodEaten < 0 ? 0 : foodEaten);
        return r > REACH_MAX ? REACH_MAX : r;
    }
    float speedMul() const { return (1.f + 0.06f * (level - 1)) * (rageT > 0 ? 1.3f : 1.f) * M_SPEED[morph] * (hasteT > 0 ? 1.4f : 1.f); }

    // ---------- التحديث ----------
    void update(float dt, const Input& in) {
        if (dt > 0.033f) dt = 0.033f;
        time += dt;
        if (state != 0) { stepWorld(dt, V2()); return; }
        stepPlayer(dt, in);
        float wantedRadius = formR() * vitalityScale();
        R += (wantedRadius - R) * clampf(7.5f * dt, 0.f, 1.f);
        stepWorld(dt, V2());
        stepRooms(dt);
        if (hp <= 0) { state = 1; emit(SFX_DEATH); endRun(false); showMsg("SPECIMEN LOST - tap to retry", 99); burst(pos, 30, 160, 0, 1.f); }
        if (pos.x < 14 * (float)TILE && pos.y > 112 * (float)TILE && pos.y < 128 * (float)TILE) { state = 2; emit(SFX_WIN); endRun(true); showMsg("YOU ESCAPED THE LAB!", 99); }
    }
    // تسجيل نتيجة الجولة مرة واحدة في التقدم المحفوظ
    void endRun(bool won) {
        if (runRecorded) return;
        runRecorded = true;
        if (level > save.bestLevel) save.bestLevel = level;
        if (eaten > save.bestEaten) save.bestEaten = eaten;
        if (bossesDown > save.bestBosses) save.bestBosses = bossesDown;
        int fl = currentFloor(); if (fl > save.bestFloor) save.bestFloor = fl;
        save.runs++;
        if (won) {
            save.wins++;
            if (save.bestTime <= 0 || time < save.bestTime) save.bestTime = time;
        } else save.deaths++;
        saveDirty = true;
    }

    void stepPlayer(float dt, const Input& in) {
        for (float* c : {&cdDash, &cdShock, &cdRage, &noPin, &throwLock, &hurt, &levelFlash, &rageT, &dashT, &cdAtk, &atkT, &beamT, &hasteT, &morphFlash, &spinT})
            if (*c > 0) *c = std::max(0.f, *c - dt);
        if (msgT > 0) msgT -= dt;
        validateHeld();
        if (morph > 0) noPin = std::max(noPin, 0.1f);   // الأشكال المتحوّلة بلا مجسات
        float ax = in.ax, ay = in.ay;
        if (std::fabs(ax) > 0.2f) facing = ax > 0 ? 1.f : -1.f;
        const float G = 700.f;

        // --- اختيار النقاط التي تتشبث بها المجسات ---
        pinsCount = 0; int below = 0;
        V2 mv(ax, (ay > 0.35f || ay < -0.35f) ? ay : 0.9f);
        if (std::fabs(ax) < 0.2f && std::fabs(ay) < 0.35f) mv = V2(0, 1);
        mv = norm(mv);
        manualIdx = (in.aimOn && in.aimIdx >= 0 && in.aimIdx < nT) ? in.aimIdx : -1;
        aimOn = in.aimOn; aim = V2(in.aimX, in.aimY);
        for (int i = 0; i < nT; i++) {
            Tentacle& tt = t[i];
            const V2 root = rootFor(i);
            tt.cd = std::max(0.f, tt.cd - dt);
            if (isHeldArm(i)) { tt.pinned = false; continue; }
            if (!isAutoLeg(i)) {
                // ===== مجس حر: يتحكم به اللاعب باللمس، أو يتمايل وحده كالرسم =====
                bool mine = aimOn && (manualIdx == i || (in.aimIdx == -2 && !(i >= 1 && i <= 3)));
                float armMax = reach * 0.97f;
                if (tt.pinned) {
                    float L = len(tt.pin - root);
                    if (!mine || L > armMax || noPin > 0 || !pinStillAttached(tt)) { tt.pinned = false; tt.cd = 0.2f; }
                }
                if (mine) {
                    V2 tg = aim + (in.aimIdx == -2 ? V2(std::cos(i * 2.4f), std::sin(i * 2.4f)) * (9.f + 3.f * (i % 4)) : V2());
                    V2 d = tg - root; float l = len(d);
                    if (l > armMax) { tg = root + d * (armMax / l); l = armMax; }
                    tt.target = tg;
                    if (!tt.pinned && tt.cd <= 0 && noPin <= 0) {
                        V2 hit;
                        // تثبيت بالسطح: إن لامس الطرف الصلب أو دخل فيه
                        if (solidPx(tg) && raycast(root, d, l + 4.f, hit)) { setPin(tt, hit, root); }
                        else if (raycast(root, d, l + 2.f, hit) && len(hit - tg) < 7.f) setPin(tt, hit, root);
                    }
                    // مسك الأهداف بطرف المجس
                    if (!tt.pinned && held < 0 && throwLock <= 0) {
                        V2 tip = tt.p[Tentacle::N];
                        for (int bi = 0; bi < (int)bodies.size(); bi++) {
                            Body& b = bodies[bi]; if (!canGrab(b)) continue;
                            if (len(b.pos - tip) < b.r + 6.f && len(b.pos - root) < reach) { held = bi; heldArm = i; b.st = B_HELD; b.stun = 0; break; }
                        }
                    }
                } else if (!tt.pinned) {
                    static const float wa[MAX_T] = {-2.3f, -0.4f, -1.2f, -2.0f, -0.55f, -1.6f, -0.1f, 0.25f, -1.0f, -1.8f, 0.05f, -0.8f};
                    float a = wa[i] + 0.28f * std::sin(time * 1.7f + i * 1.9f);
                    float dist = reach * (0.62f + 0.12f * std::sin(time * 1.3f + i) + 0.04f * (i % 4));
                    const float side = (i >= 4 && (i & 1)) ? -1.f : 1.f;   // extra tendrils sprawl to both sides
                    tt.target = root + V2(facing * side * std::cos(a), std::sin(a)) * dist - vel * (0.16f + 0.02f * i) + V2(0, std::min(vel.y, 0.f) * -0.04f);
                    if (atkT > 0) { float pr = 1.f - atkT / 0.2f; float an = std::atan2(atkDir.y, atkDir.x) + (pr - 0.5f) * 1.7f * ((i & 1) ? 1.f : -1.f); tt.target = root + V2(std::cos(an), std::sin(an)) * (reach * 0.95f); }
                    { V2 dd = tt.target - root; float l2 = len(dd), mx = reach * 0.97f; if (l2 > mx) tt.target = root + dd * (mx / l2); }
                }
                if (tt.pinned) { pinsCount++; if (isFloorAnchor(tt)) below++; }
                continue;
            }
            // ===== رجل تلقائية =====
            if (tt.pinned && autoLegShouldRelease(tt, pos, ax, R, reach, noPin, ay)) {
                tt.pinned = false;
                tt.cd = 0.08f + 0.025f * i;
            }
            if (!tt.pinned && tt.cd <= 0 && noPin <= 0) {
                // Sweep a stable five-ray fan around the intended movement.
                // The deterministic spread prevents legs from flickering between
                // different wall/ceiling tiles as random offsets change per frame.
                for (int tr = 0; tr < 5; tr++) {
                    V2 dir = surfaceProbeDirection(mv, i, START_T, tr);
                    V2 hit;
                    if (raycast(pos, dir, legSpan(R, reach), hit) && len(hit - pos) > R + 3) {
                        bool crowd = false;
                        for (int k = 0; k < nT; k++) if (k != i && t[k].pinned && len(t[k].pin - hit) < 7) crowd = true;
                        if (!crowd) { setPin(tt, hit, pos); break; }
                    }
                }
            }
            if (!tt.pinned) tt.target = pos + mv * (reach * 0.85f);
            if (tt.pinned) { pinsCount++; if (isFloorAnchor(tt)) below++; }
        }

        // --- القوى: أرجل نوابض ---
        V2 acc(0, G);
        int notBelow = pinsCount - below;
        float gScale = 1.f - 0.88f * clampf(notBelow / 2.f, 0.f, 1.f) * (below == 0 ? 1.f : 0.5f);
        acc.y *= gScale;
        const float k = 85.f * 4.f / 3.f, c = 9.f;
        float restLen = R + 3.5f;   // الجسم يمشي قريباً من الأرض، والمجسات تدفع وتسحب
        for (auto& tt : t) if (tt.pinned) {
            tt.age += dt;
            V2 d = tt.pin - pos; float L = len(d); if (L < 1e-3f) continue;
            V2 n = d * (1.f / L);
            float st = L - restLen;
            float f = (st > 0 ? k * st : 0.6f * k * st) - c * dot(vel, n);
            f = clampf(f, -650.f, 650.f) * clampf(tt.age / 0.10f, 0.f, 1.f);   // دخول ناعم
            acc += n * f;
            // Surface friction damps sideways slipping without cancelling motion
            // toward or away from the anchor; this stabilizes wall/ceiling climbing.
            acc += anchorSlideDamping(vel, tt.pinNormal, 2.4f);
        }
        bool supported = pinsCount > 0 || onGround;
        float spd = 95.f * speedMul();
        if (supported) {
            acc.x += ax * 900.f * speedMul();
            if (gScale < 0.6f) acc.y += ay * 700.f;       // تسلق الجدران والسقف
            if (std::fabs(ax) < 0.15f) vel.x *= std::exp(-7.f * dt);
            if (gScale < 0.6f && std::fabs(ay) < 0.15f) vel.y *= std::exp(-5.f * dt);
        } else acc.x += ax * 260.f;
        if (morph == 3) {      // شكل العين: يطير
            acc = V2(ax * 650.f * speedMul(), std::fabs(ay) > 0.15f ? ay * 650.f : 25.f);
            vel *= std::exp(-1.7f * dt);
        }
        vel += acc * dt;
        if (morph == 3) { float sp = len(vel), mxs = 170.f * speedMul(); if (sp > mxs && dashT <= 0) vel = vel * (mxs / sp); }
        else if (supported) vel.x = clampf(vel.x, -spd * 1.25f, spd * 1.25f);

        // --- قفز ---
        if (in.jump && morph == 3) { vel.y = std::min(vel.y, -190.f); burst(pos + V2(0, R), 4, 40, 2, 0.3f); emit(SFX_JUMP); noPin = 0.2f; for (auto& tt : t) tt.pinned = false; }
        else if (in.jump && (pinsCount > 0 || onGround)) {
            vel.y = -250.f - 10.f * level; vel.x += ax * 40.f; noPin = 0.18f;
            for (auto& tt : t) tt.pinned = false;
            burst(pos + V2(0, R), 6, 50, 2, 0.5f);
            emit(SFX_JUMP);
        }
        // --- حمل/رمي ---
        if (in.grab && morph == 0) {
            if (held < 0 && throwLock <= 0) {
                int best = -1; float bd = reach * 0.85f;
                for (int i = 0; i < (int)bodies.size(); i++) {
                    Body& b = bodies[i]; if (!canGrab(b)) continue;
                    float d = len(b.pos - pos);
                    if (d < bd && lineClear(pos, b.pos)) { bd = d; best = i; }
                }
                if (best >= 0) {
                    // أقرب مجس حر لطرفه الهدف
                    int ba = -1; float bdd = 1e9f;
                    for (int i = 0; i < nT; i++) if (!isAutoLeg(i)) { float dd = len(t[i].p[Tentacle::N] - bodies[best].pos); if (dd < bdd) { bdd = dd; ba = i; } }
                    if (ba < 0) ba = 0;
                    held = best; heldArm = ba; t[ba].pinned = false; bodies[best].st = B_HELD; bodies[best].stun = 0;
                }
            } else if (held >= 0) {
                Body& b = bodies[held];
                V2 dir(ax, ay);
                dir = len(dir) > 0.3f ? norm(dir) : norm(V2(facing, -0.45f));
                if (aimOn && len(aim - pos) > 6.f) dir = norm(aim - pos);      // الرمي نحو إصبعك
                b.vel = vel * 0.6f + b.vel * 0.5f + dir * power();            // + قصور ذاتي من التأرجح
                { float sp = len(b.vel), mxs = power() * 1.5f; if (sp > mxs) b.vel *= mxs / sp; }
                b.st = B_THROWN; b.angVel = rng.r(-14, 14) * (facing);
                held = -1; heldArm = -1; throwLock = 0.3f; shake = std::max(shake, 2.5f);
                emit(SFX_THROW);
            }
        }
        // --- أكل / امتصاص بقايا الزعماء ---
        if (in.eat) {
            int remnant = -1; float nearest = reach + 24.f;
            for (int i = 0; i < (int)bodies.size(); ++i) {
                const Body& candidate = bodies[i];
                if (!candidate.alive || candidate.st != B_DEAD || !info(candidate.kind).boss || bossFormBit(candidate.kind) == 0) continue;
                float d = len(candidate.pos - pos);
                if (d < nearest) { nearest = d; remnant = i; }
            }
            if (remnant >= 0) {
                Body& boss = bodies[remnant];
                const int bit = bossFormBit(boss.kind);
                boss.alive = false;
                unlocked |= bit;
                save.unlockedForms = unlocked & 7; save.version = 2; saveDirty = true;
                burst(boss.pos, 54, 145, 0, 1.1f); emit(SFX_EAT); emit(SFX_LEVELUP);
                held = -1; heldArm = -1; throwLock = 0.45f;
                morphFlash = 1.1f; shake = std::max(shake, 8.f);
                msg = std::string("BOSS ASSIMILATED! ") + KIND_NAME[boss.kind] + " FORM UNLOCKED - press FORM (T)";
                msgT = 3.5f;
            } else if (held >= 0 && held < (int)bodies.size() && bodies[held].kind != BARREL) {
                Body& b = bodies[held];
                int w = info(b.kind).edible;
                if (w <= 0) { if (msgT <= 0) showMsg("Machines can't be eaten - throw it!", 1.2f); }
                else {
                    b.alive = false; burst(b.pos, 18, 110, 0, 0.9f); emit(SFX_EAT);
                    held = -1; heldArm = -1; eaten += w; hp = std::min(maxHp, hp + 28.f * w); throwLock = 0.2f;
                    const float reachBefore = reach;
                    reach = reachFor(eaten);
                    static const int need[] = {2, 4, 7, 10, 14, 18, 23, 28, 34};
                    int lv0 = level;
                    while (level < 10 && eaten >= need[level - 1]) setLevel(level + 1);
                    if (reachBefore < REACH_MAX && reach >= REACH_MAX) showMsg("Tentacles at full length!", 2.5f);
                    else if (level == lv0) showMsg(reach > reachBefore ? "Devoured! +HP, tentacles grow" : "Devoured! +HP", 1.2f);
                }
            }
        }
        // --- قدرات ---
        if (in.ab1 && has(1) && cdDash <= 0) {
            V2 d = norm(V2(ax, ay)); if (len(d) < 0.3f) d = V2(facing, -0.1f);
            vel = d * M_DASHSP[morph]; noPin = 0.22f; cdDash = morph ? M_DASHCD[morph] : maxDash; dashT = 0.28f; burst(pos, 10, 90, 2, 0.4f);
        }
        if (in.morph) cycleMorph();
        if (in.ab2 && has(2) && cdShock <= 0 && morph == 1) {          // عاصفة الشفرات: دوران يقطع كل ما حولك
            cdShock = M_CD2[1]; shake = 5; atkT = 0.3f; atkDir = V2(facing, 0); burst(pos, 28, 170, 2, 0.5f);
            for (auto& b : bodies) if (b.alive && b.st != B_HELD && b.st != B_DEAD && len(b.pos - pos) < 82.f + b.r) {
                V2 n = norm(b.pos - pos); if (b.kind == BARREL) { b.vel += n * 260.f; continue; }
                damageBody(b, 20.f + level * 3.f, n, 330.f); if (b.alive && !info(b.kind).boss) { b.st = B_THROWN; b.vel += n * 200.f + V2(0, -90); b.angVel = rng.r(-9, 9); }
            }
        } else if (in.ab2 && has(2) && cdShock <= 0 && morph == 3) {    // دوران الشفرات: مجسات العين الحادة تدور وتقتل كل من يقترب
            cdShock = M_CD2[3]; spinT = 2.6f; shake = 5; burst(pos, 20, 150, 2, 0.5f);
        } else if (in.ab2 && has(2) && cdShock <= 0) {
            cdShock = morph == 2 ? M_CD2[2] : maxShock; float WR = morph == 2 ? 170.f : 110.f, WD = morph == 2 ? 2.2f : 1.f; shake = 7; burst(pos + V2(0, R), 30, 150, 1, 0.5f);
            { int px = (int)(pos.x / TILE), py = (int)(pos.y / TILE);
              for (int yy = py - 6; yy <= py + 6; yy++) for (int xx = px - 6; xx <= px + 6; xx++)
                  if (xx >= 0 && xx < MAPW && yy >= 0 && yy < MAPH && tiles[yy][xx] == BREAK && len(V2(xx * 16.f + 8, yy * 16.f + 8) - pos) < 100.f) { tiles[yy][xx] = AIR; burst(V2(xx * 16.f + 8, yy * 16.f + 8), 3, 90, 1, 0.5f); } }
            for (auto& b : bodies) if (b.alive && b.st != B_HELD) {
                V2 d = b.pos - pos; float l = len(d);
                if (l < WR) {
                    float f = 1.f - l / WR;
                    b.vel += norm(d) * (260.f * f + 60) + V2(0, -150 * f);
                    b.st = B_THROWN; b.angVel = rng.r(-10, 10); damageBody(b, 9 * f * WD, norm(d), 230.f * f * WD);
                }
            }
        }
        if (in.atk && cdAtk <= 0 && held < 0) {
            cdAtk = 0.38f * M_ATKCD[morph] * (hasteT > 0 ? 0.6f : 1.f); atkT = 0.2f;
            V2 dir = (aimOn && len(aim - pos) > 6.f) ? norm(aim - pos) : (len(V2(ax, ay)) > 0.3f ? norm(V2(ax, ay)) : V2(facing, -0.1f));
            if (std::fabs(dir.x) > 0.2f) facing = dir.x > 0 ? 1.f : -1.f;
            atkDir = dir;
            V2 c0 = pos + dir * (R + 18.f); float rad = 28.f + level * 2.f; bool hit = false;
            float rf = (rageT > 0 ? 1.4f : 1.f) * M_MELEE[morph];
            for (auto& b : bodies) if (b.alive && b.st != B_HELD && (len(b.pos - c0) < rad + b.r || len(b.pos - pos) < R + b.r + 12.f)) {
                V2 n = norm(b.pos - pos);
                if (b.kind == BARREL) { b.vel += n * 220.f + V2(0, -60); continue; }
                bool boss = info(b.kind).boss;
                b.vel += (n * (200.f + level * 10.f) + V2(0, -70.f)) * (boss ? 0.15f : 1.f);
                damageBody(b, (12.f + 3.f * level) * rf, n, 300.f * rf);
                if (b.alive && !boss && b.st != B_DEAD) { b.st = B_THROWN; b.angVel = rng.r(-9, 9); }
                burst(b.pos, 6, 100, 0, 0.45f); hit = true;
            }
            if (hit) { shake = std::max(shake, 4.f); emit(SFX_HIT); }
        }
        if (in.ab3 && has(3) && cdRage <= 0) {
            if (morph == 1) { cdRage = M_CD3[1]; hasteT = 5.f; showMsg("HASTE!", 1.0f); }
            else if (morph == 3) { cdRage = M_CD3[3]; explode(pos, 130.f, 420.f, 46.f); showMsg("OVERLOAD!", 1.0f); }
            else { cdRage = morph == 2 ? M_CD3[2] : maxRage; rageT = rageDur; showMsg("RAGE!", 1.0f); }
        }
        if (beamT > 0) {   // الشعاع: ضرر مستمر على طول الخط
            V2 a0 = pos + beamDir * (R + 4.f), a1 = pos + beamDir * 270.f;
            for (auto& b : bodies) if (b.alive && b.st != B_HELD && b.st != B_DEAD) {
                V2 ab = a1 - a0; float tt = clampf(dot(b.pos - a0, ab) / dot(ab, ab), 0.f, 1.f); V2 pc = a0 + ab * tt;
                if (len(b.pos - pc) < b.r + 7.f) { if (b.kind == BARREL) b.hp -= 80.f * dt; else damageBody(b, 85.f * dt, beamDir, 40.f); }
            }
            for (int k = 0; k < 17; k++) { V2 p = a0 + (a1 - a0) * (k / 16.f); int tx = (int)(p.x / TILE), ty = (int)(p.y / TILE);
                if (tx >= 0 && ty >= 0 && tx < MAPW && ty < MAPH && tiles[ty][tx] == BREAK) { tiles[ty][tx] = AIR; burst(p, 4, 90, 1, 0.5f); } }
        }

        // --- تكامل الجسم ---
        V2 n; bool gr = false;
        float prevVy = vel.y;
        float imp = moveCircle(pos, vel, R, 0.05f, dt, &n, &gr);
        if (gr && !onGround && airTime > 0.12f) {
            landSquash = clampf(prevVy / 300.f, 0.2f, 1.f);
            if (prevVy > 220.f) emit(SFX_LAND);
        }
        airTime = gr ? 0.f : airTime + dt;
        onGround = gr;
        if (landSquash > 0) landSquash = std::max(0.f, landSquash - dt * 4.f);
        stepPhase += std::fabs(vel.x) * dt * 0.08f;
        if (imp > 330) { hp -= (imp - 330) * 0.05f * takeMul(); hurt = 0.2f; emit(SFX_HURT); }
    }
    V2 rootPos() const { return pos + V2(-facing * R * 0.3f, -R * 0.45f); }
    // Each tendril grows from its own point on the rim of the core instead of
    // one shared root: slots are fixed around the upper arc so they never jump.
    V2 rootFor(int i) const {
        if (i >= 1 && i <= 3) return pos + V2((float)(i - 2) * R * 0.22f - facing * R * 0.1f, -R * 0.45f);   // support legs keep the old height
        static const float A[MAX_T] = {-2.26f, 0.f, 0.f, 0.f, -0.98f, -1.88f, -2.92f, -0.2f, -1.54f, -0.5f, -2.11f, -0.76f};
        const float a = A[i < 0 ? 0 : (i >= MAX_T ? MAX_T - 1 : i)];
        return pos + V2(std::cos(a) * R * 0.85f, -R * 0.27f + std::sin(a) * R * 0.26f);
    }
    int form() const { return level >= 10 ? 2 : (level >= 5 ? 1 : 0); }
    void validateHeld() {
        if (held < 0) return;
        if (held >= (int)bodies.size() || !bodies[held].alive || bodies[held].st != B_HELD) {
            if (held < (int)bodies.size() && bodies[held].alive && bodies[held].st == B_HELD) bodies[held].st = B_THROWN;
            held = -1;
        }
        if (held < 0) heldArm = -1;
    }
    bool isHeldArm(int i) const { return held >= 0 && i == heldArm; }
    bool isAutoLeg(int i) const { return i >= 1 && i <= 3 && i != manualIdx; }
    bool stillSolid(V2 p) const { return solidPx(p + V2(0, 0.5f)) || solidPx(p + V2(0.5f, 0)) || solidPx(p - V2(0, 0.5f)) || solidPx(p - V2(0.5f, 0)) || solidPx(p); }
    // Probe slightly inside the supporting tile. Sampling exactly at the hit
    // boundary can floor() into the neighboring air tile (notably on ceilings).
    bool pinStillAttached(const Tentacle& tt) const { return solidPx(tt.pin - tt.pinNormal * 2.0f); }
    bool isFloorAnchor(const Tentacle& tt) const { return tt.pinNormal.y < -0.5f; }
    // `ay` is the vertical stick intent. A wall/ceiling foothold left behind
    // the body along the climbing direction must let go and re-plant ahead;
    // otherwise its spring holds the body at the original anchor height and the
    // climb stalls. Floor anchors are exempt: pressing "up" on the ground must
    // not throw away the floor support.
    // How far an automatic leg may plant from the body. It used to be capped at
    // (R+3.5)*2.4 (~35px) whatever the reach, so legs stayed stubs even after the
    // organism grew. It now follows reach (80%, never beyond 95%), so legs lengthen
    // with every meal exactly like the free tendrils.
    static float legSpan(float radius, float maxReach) {
        float span = std::max((radius + 3.5f) * 2.4f, maxReach * 0.80f);
        return std::min(span, maxReach * 0.95f);
    }
    bool autoLegShouldRelease(const Tentacle& tt, V2 body, float ax, float radius,
                              float maxReach, float pinLock, float ay = 0.f) const {
        V2 d = tt.pin - body;
        bool behind = std::fabs(ax) > 0.25f &&
            dot(d, V2(ax > 0 ? 1.f : -1.f, 0)) < -radius * 0.35f;
        bool behindV = std::fabs(ay) > 0.35f && !isFloorAnchor(tt) &&
            dot(d, V2(0, ay > 0 ? 1.f : -1.f)) < -radius * 0.35f;
        float maxL = std::min(maxReach * 0.97f, legSpan(radius, maxReach) * 1.08f);
        return len(d) > maxL || behind || behindV || pinLock > 0 || !pinStillAttached(tt);
    }
    // Recover the actual cardinal tile face at a ray hit. A probe ray may
    // approach a wall diagonally; using its direction as the surface normal
    // makes friction and climbing depend on the probe angle rather than the
    // supporting face.
    V2 surfaceNormalAt(V2 hit, V2 from) const {
        const V2 faces[4] = {V2(-1, 0), V2(1, 0), V2(0, -1), V2(0, 1)};
        V2 toward = norm(from - hit), best(0, 0);
        float bestScore = -2.f;
        for (V2 face : faces) {
            bool airSide = !solidPx(hit + face * 2.5f);
            bool solidSide = solidPx(hit - face * 2.5f);
            float score = dot(toward, face);
            if (airSide && solidSide && score > bestScore) {
                best = face;
                bestScore = score;
            }
        }
        if (bestScore > -2.f) return best;
        // Fallback for ambiguous tile corners: choose the dominant probe axis.
        return std::fabs(toward.x) >= std::fabs(toward.y)
            ? V2(toward.x >= 0 ? 1.f : -1.f, 0)
            : V2(0, toward.y >= 0 ? 1.f : -1.f);
    }
    void setPin(Tentacle& tt, V2 hit, V2 from) {
        tt.pinNormal = surfaceNormalAt(hit, from);
        tt.pin = hit + tt.pinNormal * 1.5f;
        tt.pinned = true;
        tt.age = 0;
        tt.tipFrom = tt.p[Tentacle::N];
        tt.grip = 0.f;
    }
    // Deterministic fan of surface probes: overlapping legs can search slightly
    // different directions without frame-to-frame random jitter at corners.
    V2 surfaceProbeDirection(V2 movement, int appendage, int count, int attempt) const {
        static const float offsets[5] = {-0.72f, -0.36f, 0.f, 0.36f, 0.72f};
        if (attempt < 0 || attempt >= 5) return norm(movement);
        const float base = std::atan2(movement.y, movement.x);
        const float spread = (appendage - (count - 1) * 0.5f) * 0.10f;
        const float angle = base + offsets[attempt] + spread;
        return V2(std::cos(angle), std::sin(angle));
    }
    V2 anchorSlideDamping(V2 velocity, V2 normal, float strength) const { V2 tangent(-normal.y, normal.x); return tangent * (-dot(velocity, tangent) * strength); }

    // Keep articulated joints outside solid tiles. Search outward from the
    // previous joint first, so a joint slides along a wall instead of snapping
    // through it or being pulled across the whole segment.
    V2 clearTentacleJoint(V2 p, V2 fallback) const {
        if (!solidPx(p)) return p;
        for (int ring = 1; ring <= 8; ++ring) {
            const float radius = ring * 2.0f;
            for (int k = 0; k < 16; ++k) {
                const float a = (6.28318530718f * k) / 16.0f;
                V2 candidate = p + V2(std::cos(a), std::sin(a)) * radius;
                if (!solidPx(candidate)) return candidate;
            }
        }
        return solidPx(fallback) ? p : fallback;
    }

    // Carry the Verlet chain with the moving body root. Without this
    // translation inheritance, the body can move away while the chain's
    // history remains in world space, making the appendage look detached.
    void carryTentacleRoot(Tentacle& tt, V2 root) {
        V2 delta = root - tt.rootPrev;
        for (int j = 1; j <= Tentacle::N; j++) {
            tt.p[j] += delta;
            tt.q[j] += delta;
        }
        tt.rootPrev = root;
    }

    void stepTentacles(float dt) {
        for (int i = 0; i < nT; i++) {
            Tentacle& tt = t[i];
            V2 rootNow = rootFor(i);
            carryTentacleRoot(tt, rootNow);
            float full = reach / Tentacle::N * 1.12f;
            bool arm = isHeldArm(i), leg = isAutoLeg(i);
            float want = full;
            // Effective free target: a rest target inside a wall/floor cannot be
            // reached, so stop it at the first solid pixel. Otherwise the chain is
            // sized for the unreachable distance and piles up on the surface.
            V2 tgt = tt.target;
            if (!arm && !tt.pinned) {
                V2 dT = tt.target - rootNow; float lT = len(dT); V2 hitT;
                if (lT > 4.f && raycast(rootNow, dT, lT, hitT)) {
                    tgt = hitT - norm(dT) * 3.f;
                    // Blocked early by a wall or ceiling: let the tendril drape away
                    // from the surface (mirror the target) instead of bunching up
                    // against it. Floors keep the plain clamp so idle legs do not lift.
                    float hd = len(hitT - rootNow);
                    if (hd < lT * 0.5f) {
                        V2 nrm = surfaceNormalAt(hitT, rootNow);
                        if (nrm.y > -0.5f) {
                            V2 refl = dT - nrm * (2.f * dot(dT, nrm)), hit2;
                            float lR = len(refl);
                            if (lR > 4.f) {
                                if (!raycast(rootNow, refl, lR, hit2)) tgt = rootNow + refl;
                                else if (len(hit2 - rootNow) > hd) tgt = hit2 - norm(refl) * 3.f;
                            }
                        }
                    }
                }
            }
            if (arm) want = clampf(len(bodies[held].pos - rootNow) / Tentacle::N * 1.05f, full * 0.3f, full);
            if (tt.pinned) want = clampf(len(tt.pin - rootNow) / Tentacle::N * 1.04f, full * 0.3f, full);
            // A free tendril resting nearer than its full length must shorten to
            // its target distance (with a little slack for a curve). Keeping the
            // full length leaves ~25px of slack that buckles into 140-179deg folds.
            else if (!arm) want = clampf(len(tgt - rootNow) / Tentacle::N * 1.12f, full * 0.20f, full);
            if (tt.seg <= 0) tt.seg = full;
            tt.seg += (want - tt.seg) * clampf(14.f * dt, 0.f, 1.f);
            if (tt.pinned && tt.grip < 1.f) tt.grip = std::min(1.f, tt.grip + dt / Tentacle::GRIP_TIME);
            const V2 tipFix = tt.pinned ? tt.gripTip() : V2();
            float seg = tt.seg;
            // Each appendage has its own phase and subtle lateral impulse.
            // This avoids six synchronized rods and gives the tips living motion.
            tt.phase += dt * (1.65f + 0.13f * i);
            V2 axis = norm((tt.pinned ? tt.pin : tt.target) - rootNow);
            V2 side(-axis.y, axis.x);
            // فيرليه
            for (int j = 1; j <= Tentacle::N; j++) {
                V2 cur = tt.p[j], vv = (cur - tt.q[j]) * tt.damping;
                tt.q[j] = cur;
                float along = (float)j / Tentacle::N;
                float wave = std::sin(tt.phase - j * 0.52f + i * 0.73f);
                V2 undulation = side * (wave * 82.f * along * dt * dt);
                tt.p[j] = cur + vv + V2(0, ((leg || tt.pinned) ? 260.f : -60.f) * dt * dt) + undulation;
                if (j == Tentacle::N && !tt.pinned && !arm) tt.p[j] += (tgt - tt.p[j]) * clampf((i == manualIdx ? 16.f : (aimOn && !leg ? 11.f : 7.f)) * dt, 0, 1);
            }
            for (int it = 0; it < 8; it++) {
                tt.p[0] = rootNow;
                if (tt.pinned) tt.p[Tentacle::N] = tt.q[Tentacle::N] = tipFix;
                if (arm) tt.p[Tentacle::N] = tt.q[Tentacle::N] = bodies[held].pos;
                for (int j = 0; j < Tentacle::N; j++) {
                    V2 d = tt.p[j + 1] - tt.p[j]; float l = len(d); if (l < 1e-4f) continue;
                    float diff = (l - seg) / l;
                    bool fixA = (j == 0), fixB = (j + 1 == Tentacle::N && (tt.pinned || arm));
                    if (fixA && fixB) continue;
                    if (fixA) tt.p[j + 1] -= d * diff;
                    else if (fixB) tt.p[j] += d * diff;
                    else { tt.p[j] += d * (diff * 0.5f); tt.p[j + 1] -= d * (diff * 0.5f); }
                }
            }
            // تنعيم الانحناء كي تبدو المجسات منحنية مثل الرسم لا خطوطاً مكسورة
            for (int pass = 0; pass < 2; pass++)
                for (int j = 1; j < Tentacle::N; j++) tt.p[j] += ((tt.p[j - 1] + tt.p[j + 1]) * 0.5f - tt.p[j]) * tt.bendSmoothing;
            // Resolve every interior joint against the tile map after smoothing.
            // Updating previous positions as well prevents collision correction
            // from injecting a large Verlet velocity on the following frame.
            for (int j = 1; j < Tentacle::N; j++) {
                V2 before = tt.p[j];
                tt.p[j] = clearTentacleJoint(tt.p[j], tt.p[j - 1]);
                if (tt.p[j].x != before.x || tt.p[j].y != before.y) tt.q[j] = tt.p[j];
            }
            // Check every link, including root-to-first-joint and the anchored tip.
            // The old range skipped the final link, allowing a pinned tip to pull
            // the last section through a thin wall.
            for (int j = 0; j < Tentacle::N; j++) {
                V2 a = tt.p[j], b = tt.p[j + 1], d = b - a;
                float distance = len(d);
                int samples = std::max(1, (int)std::ceil(distance / 3.f));
                for (int sampleIndex = 1; sampleIndex < samples; ++sampleIndex) {
                    V2 sample = a + d * ((float)sampleIndex / samples);
                    if (!solidPx(sample)) continue;
                    V2 side = norm(V2(-d.y, d.x));
                    V2 c1 = clearTentacleJoint(sample + side * 4.f, a);
                    V2 c2 = clearTentacleJoint(sample - side * 4.f, a);
                    V2 chosen = len(c1 - sample) <= len(c2 - sample) ? c1 : c2;
                    // Keep the root and a pinned/held endpoint fixed.
                    int movable = (j + 1 == Tentacle::N && (tt.pinned || arm)) ? j : j + 1;
                    if (movable > 0) {
                        tt.p[movable] = chosen;
                        tt.q[movable] = chosen;
                    }
                    break;
                }
            }
            // أمان: لو بعدت أي نقطة أكثر من الطول الكامل عن الجذر، اسحبها
            for (int j = 1; j <= Tentacle::N; j++) {
                V2 d = tt.p[j] - tt.p[0]; float l = len(d), mxl = seg * j * tt.stretchLimit + 2.f;
                if (l > mxl && !(j == Tentacle::N && (tt.pinned || arm))) { tt.p[j] = tt.p[0] + d * (mxl / l); tt.q[j] = tt.p[j]; }
            }
        }
    }

    // ---------- ذكاء الأعداء ----------
    void shoot(Body& b, V2 dir, float speed, float dmg, float spread = 0.f) {
        float a = std::atan2(dir.y, dir.x) + spread;
        bullets.push_back({b.pos + V2(std::cos(a), std::sin(a)) * (b.r + 2.f), V2(std::cos(a), std::sin(a)) * speed, 3.f, dmg});
        shotsFired++;
        emit(SFX_SHOOT);
    }
    float mobility(const Body& b) const {
        int n = ((b.lost & P_LEG_B) ? 1 : 0) + ((b.lost & P_LEG_F) ? 1 : 0);
        int tot = (PINFO[b.kind].lf > 0) ? 2 : 0; if (!tot) return 1.f;
        return n == 0 ? 1.f : (n == 1 ? 0.55f : 0.18f);
    }
    bool canShoot(const Body& b) const { return !((b.lost & P_ARM_B) && (b.lost & P_ARM_F)); }
    bool walkStep(Body& b, float want, float dt, bool allowJump = false) {
        want *= mobility(b);
        if (want != 0) {
            float sg = want > 0 ? 1.f : -1.f;
            bool ledge = !solidPx(b.pos + V2(sg * (b.r + 4.f), b.r + 6.f));
            bool wall = solidPx(b.pos + V2(sg * (b.r + 3.f), 0));
            if (wall && allowJump && b.grounded > 0) b.vel.y = -210.f;
            else if (ledge || wall) { want = 0; b.dirx = -b.dirx; }
        }
        if (b.grounded > 0) b.vel.x += (want - b.vel.x) * clampf(10.f * dt, 0, 1);
        return want != 0;
    }
    void wanderWant(Body& b, float dt, float spd, float& want) {
        b.wander -= dt;
        if (b.wander <= 0) { b.wander = rng.r(1.f, 3.f); b.dirx = rng.f() < 0.35f ? 0.f : (rng.f() < 0.5f ? -1.f : 1.f); }
        want = b.dirx * spd;
    }
    void aiBody(Body& b, float dt) {
        const KindInfo& K = info(b.kind);
        if (b.kind == BARREL) return;
        b.flash = std::max(0.f, b.flash - dt); b.hitCd = std::max(0.f, b.hitCd - dt);
        b.angle *= std::exp(-10.f * dt);
        V2 d = pos - b.pos; float dist = len(d);
        bool aware = state == 0 && dist < K.sight && lineClear(b.pos, pos);
        if (aware) b.face = d.x > 0 ? 1.f : -1.f;
        else if (b.dirx != 0) b.face = b.dirx;
        b.shootT -= dt; b.t1 -= dt; b.t2 -= dt;
        float want = 0;
        switch (b.kind) {
        case HUMAN: {
            b.st = aware && dist < 150 ? B_FLEE : B_IDLE;
            if (b.st == B_FLEE) { want = (b.pos.x > pos.x ? 1.f : -1.f) * 62.f; b.face = -(b.pos.x > pos.x ? -1.f : 1.f); }
            else wanderWant(b, dt, 22.f, want);
            want *= mobility(b);
            if (want != 0) { float sg = want > 0 ? 1.f : -1.f; bool ledge = !solidPx(b.pos + V2(sg * 9.f, b.r + 6.f)), wall = solidPx(b.pos + V2(sg * (b.r + 3.f), 0)); if (ledge || wall) { want = 0; if (b.st != B_FLEE) b.dirx = -b.dirx; } }
            if (b.grounded > 0) b.vel.x += (want - b.vel.x) * clampf(10.f * dt, 0, 1);
        } break;
        case SOLDIER:
            b.vel.x *= std::exp(-8.f * dt);
            if (aware && b.shootT <= 0 && canShoot(b)) { b.shootT = 1.5f; shoot(b, norm(d), 210.f, 6.f, rng.r(-.05f, .05f)); }
            break;
        case HEAVY:
            if (aware) {
                want = (dist > 90 ? b.face : 0.f) * 26.f;
                if (b.shots > 0) { if (b.t2 <= 0) { shoot(b, norm(d), 190.f, 5.f, rng.r(-.06f, .06f)); b.shots--; b.t2 = 0.16f; } }
                else if (b.shootT <= 0 && canShoot(b)) { b.shootT = 2.4f; b.shots = 3; }
            } else wanderWant(b, dt, 14.f, want);
            walkStep(b, want, dt);
            break;
        case DRONE: case EYE: {
            float side = (b.home.x > pos.x) ? 1.f : -1.f;
            V2 tg = aware ? pos + V2(side * (b.kind == EYE ? 100.f : 80.f), -(b.kind == EYE ? 60.f : 75.f)) : b.home + V2(std::sin(time * 0.8f + b.home.x) * 30.f, std::sin(time * 1.3f + b.home.x) * 8.f);
            b.vel += (tg - b.pos) * (1.6f * dt) ; b.vel *= std::exp(-1.6f * dt);
            b.vel.y += std::sin(time * 3.f + b.home.x) * 10.f * dt;
            if (aware && b.shootT <= 0) {
                if (b.kind == DRONE) { b.shootT = 1.7f; shoot(b, norm(d), 200.f, 5.f); }
                else { b.shootT = 2.2f; for (int k = -1; k <= 1; k++) shoot(b, norm(d), 150.f, 4.f, k * 0.28f); }
            }
        } break;
        case SPIDER:
            if (aware) {
                if (b.grounded > 0 && b.t1 <= 0 && mobility(b) > 0.5f) { b.t1 = rng.r(1.0f, 1.8f); b.vel = V2(b.face * 130.f, -230.f); b.angVel = b.face * 3.f; }
                else if (b.grounded > 0) b.vel.x *= std::exp(-6.f * dt);
            } else { wanderWant(b, dt, 20.f, want); walkStep(b, want, dt); }
            break;
        case EXPERIMENT:
            if (aware) want = b.face * 88.f; else wanderWant(b, dt, 24.f, want);
            walkStep(b, want, dt, true);
            break;
        case MUTANT:
            if (aware) {
                if (b.phase == 0) {
                    walkStep(b, b.face * 30.f, dt);
                    if (b.t1 <= 0) { b.phase = 1; b.t2 = 0.55f; }
                } else if (b.phase == 1) {                      // تحضير الاندفاع
                    b.vel.x *= std::exp(-10.f * dt); b.flash = 0.05f;
                    if (b.t2 <= 0) { b.phase = 2; b.t2 = 1.0f; b.dirx = b.face; }
                } else {
                    if (b.grounded > 0) b.vel.x += (b.dirx * 210.f - b.vel.x) * clampf(12.f * dt, 0, 1);
                    bool wall = solidPx(b.pos + V2(b.dirx * (b.r + 4.f), 0));
                    if (wall || b.t2 <= 0) { if (wall) { shake = std::max(shake, 8.f); burst(b.pos + V2(b.dirx * b.r, 0), 8, 90, 1, 0.4f); } b.phase = 0; b.t1 = rng.r(2.5f, 4.f); b.stun = 0.6f; }
                }
            } else { b.phase = 0; wanderWant(b, dt, 12.f, want); walkStep(b, want, dt); }
            break;
        case CONTAIN: {          // عين المتحكّم: تحلّق فوقك وتطلق مراوح رصاص وتنقضّ
            float side = (b.home.x > pos.x) ? 1.f : -1.f;
            V2 tg = aware ? pos + V2(side * 140.f, -80.f + std::sin(time * 1.7f) * 30.f) : b.home + V2(std::sin(time * 0.8f) * 40.f, std::sin(time * 1.3f) * 10.f);
            if (aware && b.phase == 1) { tg = pos; if (b.t2 <= 0) b.phase = 0; }       // انقضاض
            b.vel += (tg - b.pos) * ((b.phase == 1 ? 3.2f : 1.4f) * dt); b.vel *= std::exp(-1.5f * dt);
            if (aware && b.phase == 0 && b.t1 <= 0) { b.t1 = rng.r(5.f, 7.f); b.phase = 1; b.t2 = 0.9f; b.flash = 0.2f; }
            if (aware && b.shootT <= 0 && canShoot(b)) {
                b.shootT = 2.0f; int n = 3 + (b.hp < b.maxHp * 0.5f ? 4 : 0);
                for (int k = -n / 2; k <= n / 2; k++) shoot(b, norm(d), 150.f, 5.f, k * 0.26f);
            }
            if (b.phase == 1 && dist < b.r + R + 6.f && b.hitCd <= 0 && state == 0) { hp -= 14.f * takeMul(); hurt = 0.25f; b.hitCd = 0.8f; vel += norm(d) * 200.f; shake = std::max(shake, 5.f); emit(SFX_HURT); }
        } break;
        case ELITE:
            if (aware) {
                if (b.phase == 0) {
                    want = (dist > 40 ? b.face : 0.f) * 78.f;
                    if (b.shootT <= 0 && canShoot(b)) { b.shootT = 2.4f; b.shots = 4; b.t2 = 0.f; }
                    if (b.shots > 0 && b.t2 <= 0) { shoot(b, norm(d), 230.f, 7.f, rng.r(-.07f, .07f)); b.shots--; b.t2 = 0.14f; }
                    // Telegraph gives the player time to jump before the ground shockwave.
                    if (b.t1 <= 0 && dist < 112.f) {
                        b.phase = 1; b.t1 = 3.6f; b.t2 = 0.72f;
                        b.vel.x *= 0.35f; b.shots = 0; b.flash = 0.72f;
                    }
                } else if (b.phase == 1) {
                    want = 0.f; b.vel.x *= std::exp(-9.f * dt);
                    b.flash = std::max(b.flash, 0.035f + 0.035f * std::sin(time * 34.f));
                    if (b.t2 <= 0) {
                        b.phase = 2; b.t2 = 0.28f;
                        shake = std::max(shake, 9.f);
                        burst(b.pos + V2(0, b.r), 24, 140, 1, 0.5f);
                        if (onGround && std::fabs(d.y) < 76.f && std::fabs(d.x) < 126.f && state == 0) {
                            hp -= 12.f * takeMul(); hurt = 0.3f;
                            vel.y = -250.f; vel.x += (d.x > 0 ? 1.f : -1.f) * 185.f;
                            emit(SFX_HURT);
                        }
                    }
                } else {
                    want = 0.f;
                    if (b.t2 <= 0) b.phase = 0;
                }
            } else {
                b.phase = 0; b.shots = 0;
                wanderWant(b, dt, 12.f, want);
            }
            walkStep(b, want, dt);
            break;
        default: break;
        }
        if (b.stun > 0) { b.stun -= dt; if (b.kind == MUTANT) { b.vel.x *= std::exp(-8.f * dt); } }
        // ضرر الاحتكاك بالوحش
        if (K.melee > 0 && state == 0 && b.hitCd <= 0 && dist < b.r + R + 2.f && !(b.kind == MUTANT && b.stun > 0)) {
            float dmg = K.melee * (b.kind == MUTANT && b.phase == 2 ? 1.5f : 1.f) * (rageT > 0 ? 0.6f : 1.f);
            hp -= dmg * takeMul(); hurt = 0.25f; b.hitCd = 0.7f; shake = std::max(shake, 3.f);
            V2 n = norm(d); vel += n * (b.kind == MUTANT || b.kind == ELITE ? 240.f : 120.f) + V2(0, -90.f);
            burst(pos, 5, 70, 0, 0.35f);
        }
    }

    // ---------- الغرف: قفل الأعداء وأبواب الاشتباك ----------
    int roomAt(V2 p) const {
        int tx = (int)std::floor(p.x / TILE), ty = (int)std::floor(p.y / TILE);
        for (int i = 0; i < NROOMS; i++) if (tx >= ROOMS[i].x0 && tx <= ROOMS[i].x1 && ty >= ROOMS[i].y0 && ty <= ROOMS[i].y1) return i;
        return -1;
    }
    void setDoors(int room, uint8_t v) {
        for (int i = 0; i < NDOORS; i++) if (DOORS[i].room == room) fill(DOORS[i].x, DOORS[i].y0, DOORS[i].x, DOORS[i].y1, v);
        for (int i = 0; i < NSEALS; i++) if (SEALS[i].room == room) fill(SEALS[i].x0, SEALS[i].y, SEALS[i].x1, SEALS[i].y, v);
    }
    int roomFoes(int room, bool bossOnly) const {
        int n = 0;
        for (auto& b : bodies) if (b.alive && b.room == room && b.st != B_DEAD && b.kind != BARREL && (!bossOnly || info(b.kind).boss)) n++;
        return n;
    }
    void stepRooms(float dt) {
        curRoom = roomAt(pos);
        for (int i = 0; i < NROOMS; i++) {
            char ty = ROOMS[i].type; if (ty != 'C' && ty != 'B') continue;
            if (roomCleared[i]) continue;
            const RoomDef& r = ROOMS[i];
            if (!roomLocked[i]) {
                int tx = (int)(pos.x / TILE), ty2 = (int)(pos.y / TILE);
                if (tx >= r.x0 + 3 && tx <= r.x1 - 3 && ty2 >= r.y0 && ty2 <= r.y1) {
                    roomLocked[i] = true; roomT[i] = 0; roomN[i] = roomFoes(i, false); setDoors(i, DOOR);
                    shake = std::max(shake, 4.f); emit(SFX_HURT);
                    showMsg(ty == 'B' ? "SEALED - defeat the boss!" : "SEALED - clear the room!", 2.5f);
                }
            } else {
                roomT[i] += dt;
                int left = ty == 'B' ? roomFoes(i, true) : roomFoes(i, false);
                bool done = left == 0 || (ty == 'C' && (left <= roomN[i] / 5 || roomT[i] > 90.f));
                if (done) { roomLocked[i] = false; roomCleared[i] = true; setDoors(i, AIR); showMsg("DOORS OPEN", 2.f); }
            }
        }
    }
    // حبس الأعداء داخل غرفهم (لا يخرجون من الأبواب ولا الفتحات)
    void leash(Body& b) {
        if (b.room < 0 || b.st == B_HELD) return;
        const RoomDef& r = ROOMS[b.room];
        float x0 = r.x0 * (float)TILE + b.r, x1 = (r.x1 + 1) * (float)TILE - b.r, y0 = r.y0 * (float)TILE + b.r, y1 = (r.y1 + 1) * (float)TILE - b.r;
        if (b.pos.x < x0) { b.pos.x = x0; if (b.vel.x < 0) b.vel.x = 0; b.dirx = 1; }
        if (b.pos.x > x1) { b.pos.x = x1; if (b.vel.x > 0) b.vel.x = 0; b.dirx = -1; }
        if (b.pos.y < y0) { b.pos.y = y0; if (b.vel.y < 0) b.vel.y = 0; }
        if (b.pos.y > y1) { b.pos.y = y1; if (b.vel.y > 0) b.vel.y = 0; }
    }

    void stepWorld(float dt, V2) {
        validateHeld();
        stepTentacles(dt);
        if (shake > 0) shake = std::max(0.f, shake - 22.f * dt);
        const float G = 700.f;
        // -------- الأجسام --------
        for (int i = 0; i < (int)bodies.size(); i++) {
            Body& b = bodies[i];
            if (!b.alive) continue;
            if (b.st == B_HELD) {
                if (held != i) b.st = B_THROWN;
                else {
                    V2 target = pos + V2(facing * (R + 12), -R - 8);
                    if (aimOn) { V2 r0 = rootPos(), d = aim - r0; float l = len(d), m = reach * 0.9f; target = l > m ? r0 + d * (m / l) : aim; }
                    b.vel += (target - b.pos) * (170.f * dt);
                    b.vel *= std::exp(-7.f * dt);
                    b.angVel = (b.vel.x * 0.03f);
                    if (len(b.pos - pos) > reach * 1.0f || !lineClear(b.pos, pos)) { held = -1; b.st = B_THROWN; }
                }
            } else {
                if (b.st != B_DEAD && b.st != B_THROWN) aiBody(b, dt);
                if (!(info(b.kind).flying && b.st != B_DEAD && b.st != B_THROWN)) b.vel.y += G * dt;
                { float sp = len(b.vel); if (sp > 700.f) b.vel *= 700.f / sp; }
                if (b.st == B_DEAD || b.st == B_THROWN) b.angle += b.angVel * dt;
                if (b.grounded > 0 && b.st == B_DEAD) { b.vel.x *= std::exp(-4.f * dt); b.angVel *= std::exp(-4.f * dt); }
            }
            V2 n; bool gr = false;
            float imp = moveCircle(b.pos, b.vel, b.r, b.rest, dt, &n, &gr);
            b.grounded = gr ? 0.1f : std::max(0.f, b.grounded - dt);
            if (gr && b.st == B_THROWN) {
                b.vel.x *= std::exp(-2.f * dt);
                b.angVel *= std::exp(-2.f * dt);
                if (len(b.vel) < 25.f) { b.still += dt; if (b.still > 0.5f) { b.st = (b.hp > 0 ? B_IDLE : B_DEAD); b.still = 0; b.angVel = 0; } }
                else b.still = 0;
            }
            if (b.kind == BARREL && gr) { b.vel.x *= std::exp(-1.5f * dt); b.angVel = b.vel.x / b.r; b.angle += b.angVel * dt; }
            bool dangerous = (b.st == B_THROWN) || b.kind == BARREL;
            if (imp > 150 && dangerous) {
                if (b.kind == BARREL) { if (imp > 230) { killBody(b); continue; } }
                else damageBody(b, (imp - 120) * 0.14f, norm(V2(rng.r(-1.f, 1.f), -0.7f)), imp * 0.9f);
                if (b.alive) burst(b.pos, 4, 60, b.kind == BARREL ? 1 : 0, 0.4f);
                shake = std::max(shake, std::min(6.f, imp * 0.012f));
            }
            if (!b.alive) continue;
            if (b.st == B_HELD && b.kind == BARREL) {}
        }
        // اصطدام الأجسام ببعضها
        for (size_t i = 0; i < bodies.size(); i++) {
            Body& a = bodies[i]; if (!a.alive) continue;
            for (size_t j = i + 1; j < bodies.size(); j++) {
                Body& b = bodies[j]; if (!b.alive) continue;
                V2 d = b.pos - a.pos; float l = len(d), rr = a.r + b.r;
                if (l >= rr || l < 1e-4f) continue;
                V2 n = d * (1.f / l);
                a.pos -= n * ((rr - l) * 0.5f); b.pos += n * ((rr - l) * 0.5f);
                float rv = dot(b.vel - a.vel, n);
                if (rv < 0) {
                    float J = -(1.f + 0.35f) * rv * 0.5f;
                    a.vel -= n * J; b.vel += n * J;
                    float sp = -rv;
                    if (sp > 110 && (a.st == B_THROWN || b.st == B_THROWN || a.kind == BARREL || b.kind == BARREL)) {
                        if (a.kind == BARREL || b.kind == BARREL) { if (sp > 200) { if (a.kind == BARREL) killBody(a); else killBody(b); } }
                        if (a.alive && a.kind != BARREL) damageBody(a, (sp - 90) * 0.12f, n * -1.f, sp * 1.3f);
                        if (b.alive && b.kind != BARREL) damageBody(b, (sp - 90) * 0.12f, n, sp * 1.3f);
                        if (a.alive && a.st != B_HELD && a.kind != BARREL) a.st = B_THROWN;
                        if (b.alive && b.st != B_HELD && b.kind != BARREL) b.st = B_THROWN;
                        burst((a.pos + b.pos) * 0.5f, 5, 80, 0, 0.4f);
                    }
                }
            }
        }
        // دوران العين: الشفرات تقتل الأعداء العاديين فوراً وتنهك الزعماء
        if (spinT > 0) {
            spinAng += dt * 26.f; float rad = R + 24.f;
            for (auto& b : bodies) if (b.alive && b.st != B_DEAD && b.st != B_HELD && len(b.pos - pos) < b.r + rad) {
                V2 n = norm(b.pos - pos); bool bs = info(b.kind).boss;
                if (b.kind == BARREL) { b.hp -= 60.f * dt; b.vel += n * 200.f * dt; continue; }
                if (bs) { damageBody(b, 95.f * dt, n, 60.f); b.vel += n * 120.f * dt; if (b.flash <= 0) b.flash = 0.06f; }
                else { damageBody(b, 999.f, n, 260.f); if (b.alive) { b.st = B_THROWN; b.vel += n * 260.f; } }
                if (rng.r(0, 1) < 0.5f) burst(b.pos, 3, 90, 0, 0.3f);
            }
        }
        // اندفاع الوحش يصدم الأعداء ويؤذيهم
        if (dashT > 0) for (auto& b : bodies) if (b.alive && b.st != B_HELD && b.st != B_DEAD && len(b.pos - pos) < b.r + R + 5.f) {
            V2 n = norm(b.pos - pos);
            if (b.kind != BARREL) { damageBody(b, (22.f + level * 2.f) * M_DASHDMG[morph], n, 300.f); if (b.alive && !info(b.kind).boss) { b.st = B_THROWN; b.vel += n * 260.f + V2(0, -80.f); b.angVel = rng.r(-9, 9); } }
            else b.vel += n * 300.f;
            burst(b.pos, 6, 90, 0, 0.4f); shake = std::max(shake, 3.f);
            if (info(b.kind).boss) { vel = n * -140.f; dashT = 0; }
        }
        // دفع الأجسام بالوحش (دفع فيزيائي)
        for (auto& b : bodies) {
            if (!b.alive || b.st == B_HELD) continue;
            V2 d = b.pos - pos; float l = len(d), rr = b.r + R;
            if (l < rr && l > 1e-4f) {
                V2 n = d * (1.f / l);
                b.pos += n * ((rr - l) * 0.8f);
                float rv = dot(b.vel - vel, n);
                if (rv < 0) b.vel -= n * (rv * 1.2f);
            }
        }
        // تصحيح نهائي: الدفع بين الأجسام وبالوحش قد يدخلها في الجدار
        for (auto& b : bodies) if (b.alive && b.st != B_HELD) { leash(b); V2 n; bool gg = false; collideCircle(b.pos, b.vel, b.r, 0.f, &n, &gg); if (gg) b.grounded = 0.1f; }
        // الأطراف المفصولة: أجسام صغيرة ترتد وتستقر على الأرض
        for (auto& l : limbs) {
            l.age += dt; l.v.y += G * dt;
            V2 n; bool gr = false;
            moveCircle(l.p, l.v, 3.f, 0.35f, dt, &n, &gr);
            l.a += l.av * dt;
            if (gr) { l.v.x *= std::exp(-6.f * dt); l.av *= std::exp(-7.f * dt); }
        }
        // رصاص
        for (size_t i = 0; i < bullets.size();) {
            Bullet& bl = bullets[i];
            bl.p += bl.v * dt; bl.life -= dt;
            bool rm = bl.life <= 0 || solidPx(bl.p);
            if (!rm && state == 0 && len(bl.p - pos) < R + 2) {
                hp -= bl.dmg * (rageT > 0 ? 0.5f : 1.f) * takeMul(); hurt = 0.2f; rm = true; burst(bl.p, 5, 70, 0, 0.4f); emit(SFX_HURT);
            }
            if (rm) { if (solidPx(bl.p)) burst(bl.p, 3, 50, 1, 0.25f); bullets[i] = bullets.back(); bullets.pop_back(); }
            else i++;
        }
        // جسيمات
        for (size_t i = 0; i < parts.size();) {
            Particle& p = parts[i];
            p.life -= dt; p.v.y += (p.kind == 2 ? -40.f : 500.f) * dt; p.p += p.v * dt;
            if (p.kind == 0 && solidPx(p.p)) { p.v = V2(); p.life -= dt * 4; }
            if (p.life <= 0) { parts[i] = parts.back(); parts.pop_back(); } else i++;
        }
        if (parts.size() > 700) parts.erase(parts.begin(), parts.begin() + 200);
        validateHeld();
        // تنظيف الأجسام الميتة تماماً مع الحفاظ على فهرس الحمل
        if (held < 0) bodies.erase(std::remove_if(bodies.begin(), bodies.end(), [](const Body& b) { return !b.alive; }), bodies.end());
    }
};

}  // namespace bm
