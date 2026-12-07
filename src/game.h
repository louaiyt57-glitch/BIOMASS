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

constexpr int TILE = 16, MAPW = 170, MAPH = 45;
constexpr int FR[4] = {10, 21, 32, 43};          // صف سطح كل طابق (أعلى طابق = 0)
constexpr float EXIT_X = 44.f;                    // باب الخروج أسفل اليسار
enum : uint8_t { AIR = 0, SOLID = 1, BREAK = 2 };

struct Rng {
    uint32_t s = 20261206u;
    float f() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.f; }
    float r(float a, float b) { return a + (b - a) * f(); }
};

struct Input {
    bool atk = false;
    float ax = 0, ay = 0;                       // عصا التحكم (مستمر)
    bool jump = false, grab = false, eat = false;  // ضغطة هذا الإطار
    bool ab1 = false, ab2 = false, ab3 = false;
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
    int version = 1;
    int bestLevel = 1, bestEaten = 0, bestBosses = 0, bestFloor = 0;
    int runs = 0, wins = 0, deaths = 0;
    double bestTime = 0;   // أسرع هروب من المختبر (ثوان)

    std::string toString() const {
        char b[256];
        std::snprintf(b, sizeof b,
                      "version=%d\nbestLevel=%d\nbestEaten=%d\nbestBosses=%d\nbestFloor=%d\nruns=%d\nwins=%d\ndeaths=%d\nbestTime=%.2f\n",
                      version, bestLevel, bestEaten, bestBosses, bestFloor, runs, wins, deaths, bestTime);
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
            else if (k == "bestTime") d.bestTime = std::atof(v.c_str());
        }
        d.version = 1;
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
    /*MUTANT*/     {16, 240, .10f, 0.4f, false, true, 5, 260, 16},
    /*EYE*/        {10, 45, .30f, 1.0f, true, false, 2, 240, 0},
    /*CONTAIN*/    {14, 280, .10f, 0.4f, false, true, 5, 300, 0},
    /*ELITE*/      {21, 420, .05f, 0.3f, false, true, 0, 320, 12},
    /*BARREL*/     {7, 12, .45f, 1.0f, false, false, 0, 0, 0}};
inline const KindInfo& info(Kind k) { return KI[k]; }
static const char* const KIND_NAME[KIND_COUNT] = {"Scientist", "Soldier", "Heavy Guard", "Drone", "Spider Bot", "Experiment", "MUTANT", "Flying Eye", "CONTAINMENT UNIT", "ELITE GUARD", "Barrel"};

enum { P_HEAD = 1, P_ARM_B = 2, P_ARM_F = 4, P_LEG_B = 8, P_LEG_F = 16 };
// تقسيم كل رسم إلى أجزاء: نسبة الرأس، الأرجل، الذراع الخلفي، الذراع الأمامي (0 = لا يوجد)
struct PartInfo { float hf, lf, ab, af; };
static const PartInfo PINFO[KIND_COUNT] = {
    /*HUMAN*/ {.32f, .36f, .22f, .30f}, /*SOLDIER*/ {.30f, .35f, .22f, .30f}, /*HEAVY*/ {.26f, .33f, .22f, .30f},
    /*DRONE*/ {0, 0, .25f, .25f}, /*SPIDER*/ {0, .5f, 0, 0}, /*EXPERIMENT*/ {.2f, .38f, .22f, .22f},
    /*MUTANT*/ {.3f, .3f, .25f, .3f}, /*EYE*/ {0, 0, .3f, .3f}, /*CONTAIN*/ {.2f, 0, .22f, .22f},
    /*ELITE*/ {.24f, .3f, .22f, .25f}, /*BARREL*/ {0, 0, 0, 0}};

struct Limb { V2 p, v; float a = 0, av = 0, face = 1, age = 0; Kind kind = HUMAN; uint8_t part = 0; };

struct Body {
    Kind kind = HUMAN;
    V2 pos, vel, home;
    float r = 5, hp = 20, maxHp = 20, angle = 0, angVel = 0, stun = 0, shootT = 1, dirx = 1, rest = 0.25f;
    float grounded = 0, wander = 0, still = 0, face = 1;
    float t1 = 0, t2 = 0, contact = 0, hitCd = 0, flash = 0;
    int shots = 0, phase = 0; uint8_t lost = 0;
    BState st = B_IDLE;
    bool alive = true;
};

struct Tentacle {
    static constexpr int N = 10;
    V2 p[N + 1], q[N + 1];
    bool pinned = false;
    V2 pin;
    float cd = 0;
    V2 target;
    float seg = 0, age = 0, fade = 1;
};
struct Particle { V2 p, v; float life, max; uint8_t kind; };   // kind 0 دم/سائل، 1 شرر، 2 دخان
struct Bullet { V2 p, v; float life; float dmg = 6; };

struct World {
    uint8_t tiles[MAPH][MAPW];
    // الوحش
    V2 pos, vel;
    float R = 9, hp = 100, maxHp = 100, reach = 56, facing = 1;
    int level = 1, eaten = 0;
    Tentacle t[6];
    int nT = 4;
    int held = -1, heldArm = -1, manualIdx = -1;
    bool aimOn = false; V2 aim;
    float cdDash = 0, cdShock = 0, cdRage = 0, rageT = 0;
    float maxDash = 3, maxShock = 6, maxRage = 14, rageDur = 5;
    float noPin = 0, throwLock = 0, hurt = 0, levelFlash = 0;
    int pinsCount = 0;
    bool onGround = false;
    float landSquash = 0, stepPhase = 0, airTime = 0;   // لرسم الحركة
    float dashT = 0; int bossesDown = 0;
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
    int floorAt(float y) const {
        int f = 0;
        for (int i = 1; i < 4; i++) if (y > FR[i - 1] * (float)TILE) f = i;
        return f;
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
        fill(0, 0, MAPW - 1, 0, SOLID);
        fill(0, 0, 0, MAPH - 1, SOLID);
        fill(MAPW - 1, 0, MAPW - 1, MAPH - 1, SOLID);
        for (int f = 0; f < 4; f++) fill(0, FR[f], MAPW - 1, FR[f] + 1, SOLID);
        // فتحات الانتقال بين الطوابق: يمين، يسار، يمين (مسار متعرج)
        const int gap[3] = {150, 10, 150};
        for (int f = 0; f < 3; f++) fill(gap[f], FR[f], gap[f] + 8, FR[f] + 1, AIR);
        // منصات (طابق، x0، x1، ارتفاع فوق الأرض)
        const int plat[][4] = {
            {0, 14, 26, 4}, {0, 40, 52, 6}, {0, 64, 76, 4}, {0, 88, 104, 6}, {0, 112, 124, 4},
            {1, 120, 134, 4}, {1, 96, 110, 6}, {1, 70, 84, 4}, {1, 44, 58, 6}, {1, 24, 34, 4},
            {2, 26, 38, 4}, {2, 52, 64, 6}, {2, 78, 92, 4}, {2, 104, 116, 6}, {2, 128, 140, 4},
            {3, 120, 134, 4}, {3, 94, 108, 6}, {3, 66, 80, 4}, {3, 40, 52, 6}};
        for (auto& p : plat) fill(p[1], FR[p[0]] - p[3], p[2], FR[p[0]] - p[3], SOLID);
        // أعمدة معلقة من سقف كل طابق
        const int pil[] = {30, 60, 90, 120};
        for (int f = 0; f < 4; f++) { int c0 = f == 0 ? 1 : FR[f - 1] + 2; for (int x : pil) fill(x + f * 3, c0, x + f * 3 + 1, c0 + 2 + (x / 7 + f) % 3, SOLID); }
        // جدار قابل للتفجير قبل منطقة الخروج (يحتاج برميلاً)
        fill(24, FR[3] - 9, 25, FR[3] - 1, BREAK);

        auto sp = [&](Kind k, int xt, int f, int dy = 0) { spawn(k, xt * (float)TILE + 8.f, (FR[f] - dy) * (float)TILE); };
        auto fly = [&](Kind k, int xt, int f, int up = 70) { spawn(k, xt * (float)TILE + 8.f, FR[f] * (float)TILE - up); };
        // ===== الطابق 1 (أعلى): أعداء صغار =====
        for (int x = 14; x <= 140; x += 8) sp(HUMAN, x, 0);
        sp(HUMAN, 20, 0, 4); sp(HUMAN, 46, 0, 6); sp(HUMAN, 70, 0, 4); sp(HUMAN, 95, 0, 6);
        for (int x : {40, 70, 100, 128}) sp(SOLDIER, x, 0);
        for (int x : {60, 95, 125}) fly(DRONE, x, 0, 80);
        for (int x : {30, 84, 116}) sp(BARREL, x, 0);
        // ===== الطابق 2 =====
        for (int x : {120, 100, 80, 60, 40, 24}) sp(HUMAN, x, 1);
        for (int x : {135, 110, 90, 65, 45}) sp(SOLDIER, x, 1);
        for (int x : {100, 70, 40}) sp(SPIDER, x, 1);
        for (int x : {115, 60}) sp(HEAVY, x, 1);
        for (int x : {128, 86, 52, 30}) sp(BARREL, x, 1);
        // ===== الطابق 3: زعيم متحوّر =====
        for (int x : {30, 55, 80, 105}) sp(EXPERIMENT, x, 2);
        for (int x : {65, 100, 130}) fly(EYE, x, 2, 80);
        sp(MUTANT, 118, 2);
        for (int x : {40, 75, 95}) sp(HUMAN, x, 2);
        for (int x : {60, 125}) fly(DRONE, x, 2, 80);
        for (int x : {20, 70, 110, 140}) sp(BARREL, x, 2);
        // ===== الطابق 4 (أسفل): زعماء =====
        sp(CONTAIN, 95, 3);
        sp(ELITE, 12, 3);
        for (int x : {120, 80}) sp(HEAVY, x, 3);
        for (int x : {100, 130}) sp(SPIDER, x, 3);
        for (int x : {60, 85}) sp(EXPERIMENT, x, 3);
        for (int x : {110, 140}) sp(HUMAN, x, 3);
        for (int x : {36, 40, 44, 70, 112, 140}) sp(BARREL, x, 3);

        pos = V2(56.f, FR[0] * (float)TILE - 30.f); vel = V2();
        R = 11; hp = maxHp = 100; reach = 64; nT = 4; level = 1; eaten = 0; held = -1; heldArm = -1; manualIdx = -1; aimOn = false; facing = 1;
        cdDash = cdShock = cdRage = rageT = 0; noPin = throwLock = hurt = levelFlash = dashT = 0;
        state = 0; shake = 0; time = 0; msgT = 0; bossesDown = 0;
        sfxq.clear(); runRecorded = false; saveDirty = false; shotsFired = 0;
        for (auto& tt : t) {
            tt.pinned = false; tt.cd = 0; tt.seg = 0;
            for (int j = 0; j <= Tentacle::N; j++) tt.p[j] = tt.q[j] = pos;
        }
        showMsg("ESCAPE! Descend through the lab - bosses guard the lower floors", 4.5f);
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
            hp -= dmg * 0.4f * f; hurt = 0.25f;
        }
    }

    void killBody(Body& b) {
        if (b.kind == BARREL) { b.alive = false; explode(b.pos, 62, 340, 38); return; }
        if (b.st != B_DEAD) {
            b.st = B_DEAD; burst(b.pos, info(b.kind).boss ? 40 : 10, info(b.kind).boss ? 140 : 90, 0, 0.8f);
            if (info(b.kind).boss) { bossesDown++; emit(SFX_BOSS_DOWN); shake = 12; { msg = std::string(KIND_NAME[b.kind]) + " DEFEATED! Eat it for huge power"; msgT = 3.f; } }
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
        reach = 64 + (lv - 1) * 5; maxHp += 25; hp = maxHp; R = 11 + (lv - 1) * 0.7f;
        levelFlash = 1.5f;
        int want = lv >= 10 ? 6 : (lv >= 5 ? 5 : 4);
        for (; nT < want; nT++) { t[nT].pinned = false; t[nT].cd = 0; for (int j = 0; j <= Tentacle::N; j++) t[nT].p[j] = t[nT].q[j] = pos; }
        if (lv == 5 || lv == 10) {      // تطور الشكل
            levelFlash = 2.5f; shake = 12; burst(pos, 50, 190, 0, 1.0f); burst(pos, 30, 150, 1, 0.7f);
            showMsg(lv == 5 ? "EVOLUTION! Form II - a fifth tentacle grows" : "FINAL EVOLUTION! Form III - the apex predator", 3.5f);
        }
        else if (lv == 2) showMsg("LEVEL 2! Dash unlocked");
        else if (lv == 3) showMsg("LEVEL 3! Shockwave unlocked");
        else if (lv == 4) showMsg("LEVEL 4! Rage unlocked");
        else showMsg("EVOLVED! Longer tentacles, stronger body");
    }
    // الزعماء لا يُحملون إلا بعد إنهاكهم (صحتهم <= 30%)
    bool canGrab(const Body& b) const { return b.alive && b.st != B_HELD && (!info(b.kind).boss || b.hp <= b.maxHp * 0.3f); }
    bool has(int ab) const { return level >= ab + 1; }   // 1:dash 2:shock 3:rage

    float power() const { return (330.f + level * 22.f) * (rageT > 0 ? 1.6f : 1.f); }
    float speedMul() const { return (1.f + 0.06f * (level - 1)) * (rageT > 0 ? 1.3f : 1.f); }

    // ---------- التحديث ----------
    void update(float dt, const Input& in) {
        if (dt > 0.033f) dt = 0.033f;
        time += dt;
        if (state != 0) { stepWorld(dt, V2()); return; }
        stepPlayer(dt, in);
        stepWorld(dt, V2());
        if (hp <= 0) { state = 1; emit(SFX_DEATH); endRun(false); showMsg("SPECIMEN LOST - tap to retry", 99); burst(pos, 30, 160, 0, 1.f); }
        if (pos.x < EXIT_X && pos.y > (FR[3] - 6) * (float)TILE) { state = 2; emit(SFX_WIN); endRun(true); showMsg("YOU ESCAPED THE LAB!", 99); }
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
        for (float* c : {&cdDash, &cdShock, &cdRage, &noPin, &throwLock, &hurt, &levelFlash, &rageT, &dashT, &cdAtk, &atkT})
            if (*c > 0) *c = std::max(0.f, *c - dt);
        if (msgT > 0) msgT -= dt;
        validateHeld();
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
        V2 root = rootPos();
        for (int i = 0; i < nT; i++) {
            Tentacle& tt = t[i];
            tt.cd = std::max(0.f, tt.cd - dt);
            if (isHeldArm(i)) { tt.pinned = false; continue; }
            if (!isAutoLeg(i)) {
                // ===== مجس حر: يتحكم به اللاعب باللمس، أو يتمايل وحده كالرسم =====
                bool mine = aimOn && (manualIdx == i || (in.aimIdx == -2 && !(i >= 1 && i <= 3)));
                float armMax = reach * 0.97f;
                if (tt.pinned) {
                    float L = len(tt.pin - root);
                    if (!mine || L > armMax || noPin > 0 || !stillSolid(tt.pin)) { tt.pinned = false; tt.cd = 0.2f; }
                }
                if (mine) {
                    V2 tg = aim + (in.aimIdx == -2 ? V2(std::cos(i * 2.1f), std::sin(i * 2.1f)) * 9.f : V2());
                    V2 d = tg - root; float l = len(d);
                    if (l > armMax) { tg = root + d * (armMax / l); l = armMax; }
                    tt.target = tg;
                    if (!tt.pinned && tt.cd <= 0 && noPin <= 0) {
                        V2 hit;
                        // تثبيت بالسطح: إن لامس الطرف الصلب أو دخل فيه
                        if (solidPx(tg) && raycast(root, d, l + 4.f, hit)) { tt.pinned = true; tt.pin = hit; tt.age = 0; }
                        else if (raycast(root, d, l + 2.f, hit) && len(hit - tg) < 7.f) { tt.pinned = true; tt.pin = hit; tt.age = 0; }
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
                    static const float wa[6] = {-2.3f, -0.4f, -1.2f, -2.0f, -0.85f, -1.6f};
                    float a = wa[i] + 0.28f * std::sin(time * 1.7f + i * 1.9f);
                    float dist = reach * (0.72f + 0.1f * std::sin(time * 1.3f + i));
                    tt.target = root + V2(facing * std::cos(a), std::sin(a)) * dist - vel * (0.16f + 0.02f * i) + V2(0, std::min(vel.y, 0.f) * -0.04f);
                    if (atkT > 0) { float pr = 1.f - atkT / 0.2f; float an = std::atan2(atkDir.y, atkDir.x) + (pr - 0.5f) * 1.7f * ((i & 1) ? 1.f : -1.f); tt.target = root + V2(std::cos(an), std::sin(an)) * (reach * 0.95f); }
                    { V2 dd = tt.target - root; float l2 = len(dd), mx = reach * 0.97f; if (l2 > mx) tt.target = root + dd * (mx / l2); }
                }
                if (tt.pinned) { pinsCount++; if (tt.pin.y > pos.y + 6) below++; }
                continue;
            }
            // ===== رجل تلقائية =====
            if (tt.pinned) {
                V2 d = tt.pin - pos; float L = len(d);
                bool behind = (std::fabs(ax) > 0.25f) && (dot(d, V2(ax > 0 ? 1.f : -1.f, 0)) < -R * 0.9f);
                float maxL = std::min(reach * 0.97f, (R + 3.5f) * 2.6f);
                if (L > maxL || behind || noPin > 0 || !stillSolid(tt.pin)) { tt.pinned = false; tt.cd = 0.16f + 0.05f * i; }
            }
            if (!tt.pinned && tt.cd <= 0 && noPin <= 0) {
                float base = std::atan2(mv.y, mv.x);
                for (int tr = 0; tr < 4; tr++) {
                    float off = ((i - (nT - 1) * 0.5f) * 0.32f) + ((tr & 1) ? 1 : -1) * 0.25f * (tr / 2) + rng.r(-0.1f, 0.1f);
                    V2 dir(std::cos(base + off), std::sin(base + off));
                    V2 hit;
                    if (raycast(pos, dir, std::min(reach * 0.95f, (R + 3.5f) * 2.4f), hit) && len(hit - pos) > R + 3) {
                        bool crowd = false;
                        for (int k = 0; k < nT; k++) if (k != i && t[k].pinned && len(t[k].pin - hit) < 7) crowd = true;
                        if (!crowd) { tt.pinned = true; tt.pin = hit; tt.age = 0; break; }
                    }
                }
            }
            if (!tt.pinned) tt.target = pos + mv * (reach * 0.85f);
            if (tt.pinned) { pinsCount++; if (tt.pin.y > pos.y + 6) below++; }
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
        }
        bool supported = pinsCount > 0 || onGround;
        float spd = 95.f * speedMul();
        if (supported) {
            acc.x += ax * 900.f * speedMul();
            if (gScale < 0.6f) acc.y += ay * 700.f;       // تسلق الجدران والسقف
            if (std::fabs(ax) < 0.15f) vel.x *= std::exp(-7.f * dt);
            if (gScale < 0.6f && std::fabs(ay) < 0.15f) vel.y *= std::exp(-5.f * dt);
        } else acc.x += ax * 260.f;
        vel += acc * dt;
        if (supported) vel.x = clampf(vel.x, -spd * 1.25f, spd * 1.25f);

        // --- قفز ---
        if (in.jump && (pinsCount > 0 || onGround)) {
            vel.y = -250.f - 10.f * level; vel.x += ax * 40.f; noPin = 0.18f;
            for (auto& tt : t) tt.pinned = false;
            burst(pos + V2(0, R), 6, 50, 2, 0.5f);
            emit(SFX_JUMP);
        }
        // --- حمل/رمي ---
        if (in.grab) {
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
        // --- أكل ---
        if (in.eat && held >= 0 && bodies[held].kind != BARREL) {
            Body& b = bodies[held];
            int w = info(b.kind).edible;
            if (w <= 0) { if (msgT <= 0) showMsg("Machines can't be eaten - throw it!", 1.2f); }
            else {
                bool bossEat = info(b.kind).boss;
                b.alive = false; burst(b.pos, bossEat ? 40 : 18, 110, 0, 0.9f); emit(SFX_EAT);
                held = -1; heldArm = -1; eaten += w; hp = std::min(maxHp, hp + 28.f * w); throwLock = 0.2f;
                static const int need[] = {2, 4, 7, 10, 14, 18, 23, 28, 34};
                int lv0 = level;
                while (level < 10 && eaten >= need[level - 1]) setLevel(level + 1);
                if (level == lv0) showMsg(bossEat ? "BOSS DEVOURED! Huge power!" : "Devoured! +HP", 1.2f);
            }
        }
        // --- قدرات ---
        if (in.ab1 && has(1) && cdDash <= 0) {
            V2 d = norm(V2(ax, ay)); if (len(d) < 0.3f) d = V2(facing, -0.1f);
            vel = d * 420.f; noPin = 0.22f; cdDash = maxDash; dashT = 0.28f; burst(pos, 10, 90, 2, 0.4f);
        }
        if (in.ab2 && has(2) && cdShock <= 0) {
            cdShock = maxShock; shake = 7; burst(pos + V2(0, R), 30, 150, 1, 0.5f);
            for (auto& b : bodies) if (b.alive && b.st != B_HELD) {
                V2 d = b.pos - pos; float l = len(d);
                if (l < 110) {
                    float f = 1.f - l / 110.f;
                    b.vel += norm(d) * (260.f * f + 60) + V2(0, -150 * f);
                    b.st = B_THROWN; b.angVel = rng.r(-10, 10); damageBody(b, 9 * f, norm(d), 230.f * f);
                }
            }
        }
        if (in.atk && cdAtk <= 0 && held < 0) {
            cdAtk = 0.38f; atkT = 0.2f;
            V2 dir = (aimOn && len(aim - pos) > 6.f) ? norm(aim - pos) : (len(V2(ax, ay)) > 0.3f ? norm(V2(ax, ay)) : V2(facing, -0.1f));
            if (std::fabs(dir.x) > 0.2f) facing = dir.x > 0 ? 1.f : -1.f;
            atkDir = dir;
            V2 c0 = pos + dir * (R + 18.f); float rad = 28.f + level * 2.f; bool hit = false;
            float rf = rageT > 0 ? 1.4f : 1.f;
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
        if (in.ab3 && has(3) && cdRage <= 0) { cdRage = maxRage; rageT = rageDur; showMsg("RAGE!", 1.0f); }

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
        if (imp > 330) { hp -= (imp - 330) * 0.05f; hurt = 0.2f; emit(SFX_HURT); }
    }
    V2 rootPos() const { return pos + V2(-facing * R * 0.3f, -R * 0.45f); }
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

    void stepTentacles(float dt) {
        for (int i = 0; i < nT; i++) {
            Tentacle& tt = t[i];
            float full = reach / Tentacle::N * 1.12f;
            bool arm = isHeldArm(i), leg = isAutoLeg(i);
            float want = full;
            if (arm) want = clampf(len(bodies[held].pos - rootPos()) / Tentacle::N * 1.05f, full * 0.3f, full);
            if (tt.pinned) want = clampf(len(tt.pin - rootPos()) / Tentacle::N * 1.04f, full * 0.3f, full);
            if (tt.seg <= 0) tt.seg = full;
            tt.seg += (want - tt.seg) * clampf(14.f * dt, 0.f, 1.f);
            float seg = tt.seg;
            // فيرليه
            for (int j = 1; j <= Tentacle::N; j++) {
                V2 cur = tt.p[j], vv = (cur - tt.q[j]) * 0.97f;
                tt.q[j] = cur;
                tt.p[j] = cur + vv + V2(0, ((leg || tt.pinned) ? 260.f : -60.f) * dt * dt);
                if (j == Tentacle::N && !tt.pinned && !arm) tt.p[j] += (tt.target - tt.p[j]) * clampf((i == manualIdx ? 16.f : (aimOn && !leg ? 11.f : 7.f)) * dt, 0, 1);
            }
            for (int it = 0; it < 8; it++) {
                tt.p[0] = rootPos();
                if (tt.pinned) tt.p[Tentacle::N] = tt.pin;
                if (arm) tt.p[Tentacle::N] = bodies[held].pos;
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
                for (int j = 1; j < Tentacle::N; j++) tt.p[j] += ((tt.p[j - 1] + tt.p[j + 1]) * 0.5f - tt.p[j]) * 0.4f;
            for (int j = 1; j < Tentacle::N; j++)
                for (int k = 0; k < 5 && solidPx(tt.p[j]); k++) tt.p[j] = (tt.p[j] + tt.p[j - 1]) * 0.5f;
            // أمان: لو بعدت أي نقطة أكثر من الطول الكامل عن الجذر، اسحبها
            for (int j = 1; j <= Tentacle::N; j++) {
                V2 d = tt.p[j] - tt.p[0]; float l = len(d), mxl = seg * j * 1.25f + 2.f;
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
        case CONTAIN:
            b.vel.x *= std::exp(-8.f * dt);
            if (aware && b.t1 <= 0) {
                b.t1 = rng.r(3.2f, 4.5f);
                burst(b.pos, 14, 100, 2, 0.5f);
                for (int q = 0; q < 14; q++) {
                    float off = ((q & 1) ? 1 : -1) * (30.f + 17.f * (q / 2)) * (dist > 20 ? 1.f : 0.f);
                    V2 p(pos.x + off + rng.r(-6, 6), b.pos.y);
                    bool free = !solidPx(p) && !solidPx(p + V2(b.r, 0)) && !solidPx(p - V2(b.r, 0)) && !solidPx(p - V2(0, b.r)) && solidPx(p + V2(0, b.r + 2.f));
                    if (free && lineClear(p, pos)) { b.pos = p; b.vel = V2(); break; }
                }
                burst(b.pos, 14, 100, 2, 0.5f);
                b.shots = 5; b.t2 = 0.3f;
            }
            if (b.shots > 0 && b.t2 <= 0) { b.t2 = 0.07f; b.shots = 0; for (int k = -3; k <= 3; k++) shoot(b, norm(pos - b.pos), 140.f, 5.f, k * 0.24f); }
            break;
        case ELITE:
            if (aware) {
                want = (dist > 48 ? b.face : 0.f) * 36.f;
                if (b.shootT <= 0 && canShoot(b)) { b.shootT = 2.4f; b.shots = 4; b.t2 = 0.f; }
                if (b.shots > 0 && b.t2 <= 0) { shoot(b, norm(d), 230.f, 7.f, rng.r(-.07f, .07f)); b.shots--; b.t2 = 0.14f; }
                if (b.t1 <= 0 && dist < 72) {                      // ضربة أرضية
                    b.t1 = 2.8f; shake = std::max(shake, 9.f); burst(b.pos + V2(0, b.r), 24, 140, 1, 0.5f);
                    if (onGround && dist < 90) { vel.y = -230.f; vel.x += (d.x > 0 ? 1.f : -1.f) * 160.f; hp -= 12.f; hurt = 0.3f; emit(SFX_HURT); }
                }
            } else wanderWant(b, dt, 12.f, want);
            walkStep(b, want, dt);
            break;
        default: break;
        }
        if (b.stun > 0) { b.stun -= dt; if (b.kind == MUTANT) { b.vel.x *= std::exp(-8.f * dt); } }
        // ضرر الاحتكاك بالوحش
        if (K.melee > 0 && state == 0 && b.hitCd <= 0 && dist < b.r + R + 2.f && !(b.kind == MUTANT && b.stun > 0)) {
            float dmg = K.melee * (b.kind == MUTANT && b.phase == 2 ? 1.5f : 1.f) * (rageT > 0 ? 0.6f : 1.f);
            hp -= dmg; hurt = 0.25f; b.hitCd = 0.7f; shake = std::max(shake, 3.f);
            V2 n = norm(d); vel += n * (b.kind == MUTANT || b.kind == ELITE ? 240.f : 120.f) + V2(0, -90.f);
            burst(pos, 5, 70, 0, 0.35f);
        }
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
        // اندفاع الوحش يصدم الأعداء ويؤذيهم
        if (dashT > 0) for (auto& b : bodies) if (b.alive && b.st != B_HELD && b.st != B_DEAD && len(b.pos - pos) < b.r + R + 5.f) {
            V2 n = norm(b.pos - pos);
            if (b.kind != BARREL) { damageBody(b, 22.f + level * 2.f, n, 300.f); if (b.alive && !info(b.kind).boss) { b.st = B_THROWN; b.vel += n * 260.f + V2(0, -80.f); b.angVel = rng.r(-9, 9); } }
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
        for (auto& b : bodies) if (b.alive && b.st != B_HELD) { V2 n; bool gg = false; collideCircle(b.pos, b.vel, b.r, 0.f, &n, &gg); if (gg) b.grounded = 0.1f; }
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
                hp -= bl.dmg * (rageT > 0 ? 0.5f : 1.f); hurt = 0.2f; rm = true; burst(bl.p, 5, 70, 0, 0.4f); emit(SFX_HURT);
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
