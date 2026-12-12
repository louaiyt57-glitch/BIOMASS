// BIOMASS - واجهة الرسم واللمس (raylib). الرسم بدقة 480x270 ثم تكبير بكسلي.
#include "raylib.h"
#include "game.h"
#include "body_blob.h"
#include "ui.h"
#include "sprites.h"
#include "sprites_enemies.h"
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <vector>
#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

using namespace bm;
using bm::Btn; using bm::JOY; using bm::B_JUMP; using bm::B_GRAB; using bm::B_EAT;
using bm::B_AB; using bm::B_GEAR; using bm::B_ATK;

static const int VW = 480, VH = 270;
static inline Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static inline Vector2 P(V2 v, float ox, float oy) { return Vector2{std::floor(v.x - ox + 0.5f), std::floor(v.y - oy + 0.5f)}; }
static inline V2 rot(V2 p, float a) { float c = std::cos(a), s = std::sin(a); return V2(p.x * c - p.y * s, p.x * s + p.y * c); }

static inline bool inBtn(const Btn& b, Vector2 p, float pad = 8) { return bm::inBtn(b, p.x, p.y, pad); }

static World W;
static float camX = 0, camY = 0; static bool demoLock = false;
static void snapCam() {
    camX = clampf(W.pos.x - 240.f, 0, MAPW * TILE - 480.f);
    camY = clampf(W.pos.y - 270.f * 0.55f, 0, MAPH * TILE - 270.f);
}

// ------------------------------------------------------------ صوت
// الأصوات مؤثرات مولّدة محليًا في assets/audio؛ إن غاب الجهاز أو الملفات تُستهلك الأحداث بصمت.
static Sound gSfx[SFX_COUNT]; static bool gAudio = false;
static void loadAudio() {
    if (!IsAudioDeviceReady()) {
        gAudio = false;
        TraceLog(LOG_WARNING, "BIOMASS audio: device not ready, playing silent");
        return;
    }
    static const char* roots[3] = {"assets/audio/", "../assets/audio/", "../../assets/audio/"};
    int ok = 0;
    for (int i = 0; i < SFX_COUNT; i++) {
        for (int r = 0; r < 3 && !IsSoundValid(gSfx[i]); r++) {
            const char* path = TextFormat("%s%s", roots[r], SFX_FILE[i]);
            if (!FileExists(path)) continue;
            gSfx[i] = LoadSound(path);
            if (IsSoundValid(gSfx[i])) { SetSoundVolume(gSfx[i], 0.55f); ok++; }
            else TraceLog(LOG_WARNING, "BIOMASS audio: failed to load %s", path);
        }
    }
    gAudio = ok > 0;
    TraceLog(LOG_INFO, "BIOMASS audio: %d/%d sounds loaded", ok, (int)SFX_COUNT);
}
static void unloadAudio() {
    for (int i = 0; i < SFX_COUNT; i++) if (IsSoundValid(gSfx[i])) UnloadSound(gSfx[i]);
}
static void playEvents() {
    bool played[SFX_COUNT] = {false};
    for (uint8_t s : W.sfxq) {
        if (s >= SFX_COUNT || played[s]) continue;   // صوت واحد لكل نوع في الإطار
        played[s] = true;
        if (gAudio && IsSoundValid(gSfx[s])) PlaySound(gSfx[s]);
    }
    W.sfxq.clear();
}

// ------------------------------------------------------------ حفظ التقدم
// الكتابة ذرّية: ملف مؤقت + fsync ثم إعادة تسمية فوق الملف القديم، مع نسخة
// احتياطية .bak، حتى لا يترك انهيار منتصف الكتابة ملف حفظ تالفاً.
static const char* savePath() { return TextFormat("%s/biomass.sav", GetWorkingDirectory()); }
static const char* saveTempPath() { return TextFormat("%s/biomass.sav.tmp", GetWorkingDirectory()); }
static const char* saveBackupPath() { return TextFormat("%s/biomass.sav.bak", GetWorkingDirectory()); }

static bool readWholeFile(const char* path, std::string& out) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    char buf[512]; size_t n; bool ok = true;
    out.clear();
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) {
        out.append(buf, n);
        if (out.size() > 64 * 1024) { ok = false; break; }   // ملف حفظ معقول فقط
    }
    if (std::ferror(f)) ok = false;
    std::fclose(f);
    return ok && !out.empty();
}

static bool loadSave(SaveData& d) {
    std::string s;
    auto looksValid = [](const std::string& t) { return t.find("version=") != std::string::npos; };
    if (readWholeFile(savePath(), s) && looksValid(s) && d.parse(s)) return true;
    if (readWholeFile(saveBackupPath(), s) && looksValid(s) && d.parse(s)) {
        TraceLog(LOG_WARNING, "BIOMASS save: primary unreadable, restored from backup");
        return true;
    }
    TraceLog(LOG_WARNING, "BIOMASS save: no readable save file, starting fresh");
    return false;
}

static bool writeSave(const SaveData& d) {
    const char* tmp = saveTempPath();
    FILE* f = std::fopen(tmp, "wb");
    if (!f) { TraceLog(LOG_WARNING, "BIOMASS save: cannot open %s", tmp); return false; }
    const std::string s = d.toString();
    bool ok = std::fwrite(s.data(), 1, s.size(), f) == s.size();
    ok = std::fflush(f) == 0 && ok;
#if defined(__unix__) || defined(__APPLE__)
    if (ok) ok = fsync(fileno(f)) == 0;
#endif
    ok = std::fclose(f) == 0 && ok;
    if (!ok) { std::remove(tmp); TraceLog(LOG_WARNING, "BIOMASS save: write failed"); return false; }

    // احتفظ بالنسخة السابقة، ثم استبدل الملف الأساسي بالنسخة المؤقتة.
    std::remove(saveBackupPath());
    std::rename(savePath(), saveBackupPath());
    if (std::rename(tmp, savePath()) != 0) {
        TraceLog(LOG_WARNING, "BIOMASS save: rename failed");
        std::rename(saveBackupPath(), savePath());
        return false;
    }
    return true;
}

// ------------------------------------------------------------ خلفية
// لوحات الطوابق الأربع (836x470) مصغّرة للنصف 1:1 مع البكسل: 418x235.
static const int BG_W = 418, BG_H = 235;
static const float BG_GROUND = 199.f;          // صف أرضية اللوحة بعد التصغير
static Texture2D gBg[4]; static bool gBgOk = false;

static void loadBackgrounds() {
    static const char* names[4] = {"01_top_research_lab.png", "02_reactor_maintenance.png",
                                   "03_bio_containment.png", "04_boss_containment.png"};
    static const char* roots[3] = {"assets/backgrounds/", "../assets/backgrounds/", "../../assets/backgrounds/"};
    int loaded = 0;
    for (int f = 0; f < 4; f++) {
        for (int r = 0; r < 3 && gBg[f].id == 0; r++) {
            const char* path = TextFormat("%s%s", roots[r], names[f]);
            if (!FileExists(path)) continue;
            Image im = LoadImage(path);
            if (im.data == nullptr || im.width <= 0 || im.height <= 0) {
                TraceLog(LOG_WARNING, "BIOMASS backgrounds: cannot decode %s", path);
                UnloadImage(im); continue;
            }
            // الصورة الأصلية 836x471 تبقى كما هي على القرص؛ هنا تصغير 1:2
            // بمرشّح الجار الأقرب بدون قصّ لأي صف من الرسم الأصلي.
            ImageResizeNN(&im, BG_W, BG_H);
            gBg[f] = LoadTextureFromImage(im);
            SetTextureFilter(gBg[f], TEXTURE_FILTER_POINT);
            UnloadImage(im);
            if (gBg[f].id > 0) {
                loaded++;
                TraceLog(LOG_INFO, "BIOMASS backgrounds: floor %d <- %s (%dx%d)", f, path, BG_W, BG_H);
            }
        }
        if (gBg[f].id == 0) TraceLog(LOG_WARNING, "BIOMASS backgrounds: floor %d using procedural art", f);
    }
    gBgOk = loaded > 0;
    TraceLog(LOG_INFO, "BIOMASS backgrounds: %d/4 loaded", loaded);
}

// لوحة الطابق مرسومة في شريطها العمودي فقط، وأرضيتها منطبقة على صف الأرض
static void drawBgFloor(int f, float oy) {
    if (gBg[f].id == 0) return;
    // لوحة المنطقة تملأ الشاشة (تباعد حركة خفيف)، منفصلة عن التصادم
    float sc = (float)VH / BG_H, pw = BG_W * sc;
    static const Color tint[4] = {C(214, 224, 240), C(255, 233, 216), C(238, 214, 224), C(255, 190, 196)};
    float off = std::fmod(camX * 0.35f, pw);
    if (off < 0) off += pw;
    (void)oy;
    for (float x = -off - pw; x < VW + pw; x += pw)
        DrawTexturePro(gBg[f], Rectangle{0, 0, (float)BG_W, (float)BG_H}, Rectangle{std::floor(x), 0, std::ceil(pw), (float)VH}, Vector2{0, 0}, 0, tint[f]);
}

// خلفية بديلة مرسومة بالكود حين لا توجد ملفات اللوحات
static void drawProceduralBackdrop(float t) {
    // أنابيب بعيدة
    float po = std::fmod(camX * 0.30f, 96.f);
    for (int k = -1; k < 7; k++) {
        int x = (int)(k * 96 - po + 20);
        DrawRectangle(x, 0, 9, VH, C(26, 12, 17)); DrawRectangle(x + 2, 0, 2, VH, C(44, 20, 28));
        DrawRectangle(x - 2, 60 + (k & 1) * 70, 13, 5, C(38, 17, 24));
    }
    // خزانات التجارب
    float to = camX * 0.55f;
    int k0 = (int)std::floor(to / 520.f) - 1;
    float vo = -std::fmod(camY * 0.6f, 352.f);
    for (int rw = -1; rw <= 2; rw++) for (int k = k0; k < k0 + 4; k++) {
        float sx = k * 520.f + 260.f - to;
        if (sx < -90 || sx > VW + 90) continue;
        int x = (int)sx; int vy = (int)(vo + rw * 352.f);
        if (vy < -230 || vy > VH) continue;
        DrawRectangle(x - 46, 28 + vy, 92, 190, C(22, 10, 15));
        DrawRectangleGradientV(x - 40, 40 + vy, 80, 170, C(120, 18, 34, 200), C(60, 8, 18, 220));
        DrawEllipse(x + ((k & 1) ? 4 : -4), 140 + vy, 30, 40, C(34, 6, 12));
        DrawCircle(x + 14, 122 + vy, 8, C(100, 20, 30)); DrawCircle(x + 16, 122 + vy, 4, C(20, 4, 8));
        DrawRectangle(x - 48, 22 + vy, 96, 10, C(48, 26, 34)); DrawRectangle(x - 48, 216 + vy, 96, 12, C(48, 26, 34));
        int a = 150 + (int)(80 * std::sin(t * 3 + k));
        DrawRectangle(x - 22, 24 + vy, 44, 3, C(255, 40, 60, a));
        for (int b = 0; b < 8; b++) { float by = 200 - std::fmod(t * 20 + b * 25 + k * 13, 150.f); DrawRectangle(x - 30 + (b * 9) % 60, (int)by + vy, 2, 2, C(255, 90, 100, 90)); }
    }
    // شاشات تحذير
    float wo = camX * 0.8f;
    int j0 = (int)std::floor(wo / 760.f) - 1;
    for (int j = j0; j < j0 + 3; j++) {
        float sx = j * 760.f + 300.f - wo;
        if (sx < -60 || sx > VW + 60) continue;
        int x = (int)sx, blink = (std::fmod(t, 1.2f) < 0.7f) ? 255 : 120;
        DrawRectangle(x - 30, 70, 60, 46, C(34, 18, 24)); DrawRectangle(x - 27, 73, 54, 40, C(60, 8, 16));
        DrawTriangle(Vector2{(float)x, 78}, Vector2{(float)x - 12, 104}, Vector2{(float)x + 12, 104}, C(255, 50, 70, blink));
        DrawTriangle(Vector2{(float)x, 85}, Vector2{(float)x - 7, 101}, Vector2{(float)x + 7, 101}, C(60, 8, 16));
        DrawRectangle(x - 1, 88, 2, 8, C(255, 50, 70, blink)); DrawRectangle(x - 1, 98, 2, 2, C(255, 50, 70, blink));
    }
}

static void drawBackground(float t) {
    DrawRectangleGradientV(0, 0, VW, VH, C(14, 6, 10), C(8, 3, 6));
    if (gBgOk) {
        { int zf = W.floorAt(camY + VH * 0.5f); if (gBg[zf].id > 0) drawBgFloor(zf, camY); }
        if (gBg[W.floorAt(camY + VH * 0.5f)].id == 0) drawProceduralBackdrop(t);
        DrawRectangle(0, 0, VW, VH, C(12, 5, 9, 46));   // تغميق لقراءة المقدمة
    } else {
        drawProceduralBackdrop(t);
    }
}

static void drawTiles(float ox, float oy, float t) {
    int x0 = std::max(0, (int)(ox / TILE) - 1), x1 = std::min(MAPW - 1, (int)((ox + VW) / TILE) + 1);
    int y0 = std::max(0, (int)(oy / TILE) - 1), y1 = std::min(MAPH - 1, (int)((oy + VH) / TILE) + 1);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        uint8_t v = W.tiles[y][x]; if (!v) continue;
        int px = (int)(x * TILE - ox), py = (int)(y * TILE - oy);
        if (v == SOLID) {
            bool up = W.solidAt(x, y - 1), dn = W.solidAt(x, y + 1);
            DrawRectangle(px, py, TILE, TILE, C(30, 20, 26));
            DrawRectangle(px, py, TILE, 1, up ? C(40, 26, 34) : C(92, 44, 54));
            if (!up) DrawRectangle(px, py + 1, TILE, 2, C(58, 30, 38));
            if (!dn) DrawRectangle(px, py + TILE - 2, TILE, 2, C(18, 10, 14));
            DrawRectangle(px + 2, py + 5, 2, 2, C(48, 32, 40)); DrawRectangle(px + 12, py + 11, 2, 2, C(48, 32, 40));
            if (!up && y > 0) { DrawRectangle(px, py + 3, TILE, 2, ((x + (int)0) & 1) ? C(150, 36, 36) : C(60, 24, 28)); }
        } else if (v == DOOR) {
            DrawRectangle(px, py, TILE, TILE, C(52, 30, 30));
            for (int s = 0; s < TILE; s += 8) { DrawRectangle(px + s, py + (((y + s / 8) & 1) ? 8 : 0), 8, 8, C(200, 150, 30)); DrawRectangle(px + 2, py, 2, TILE, C(24, 14, 14)); }
            DrawRectangle(px, py, 1, TILE, C(255, 90, 60, 160)); DrawRectangle(px + TILE - 1, py, 1, TILE, C(255, 90, 60, 160));
        } else {
            DrawRectangle(px, py, TILE, TILE, C(78, 36, 34));
            DrawRectangle(px, py, TILE, 2, C(120, 56, 48)); DrawRectangle(px, py + TILE - 2, TILE, 2, C(40, 16, 18));
            DrawLineEx(Vector2{(float)px + 2, (float)py + 3}, Vector2{(float)px + 13, (float)py + 13}, 1, C(30, 10, 12));
            DrawLineEx(Vector2{(float)px + 13, (float)py + 3}, Vector2{(float)px + 3, (float)py + 13}, 1, C(30, 10, 12));
            DrawRectangle(px + 6, py + 6, 4, 4, C(200, 90, 40, 140 + (int)(60 * std::sin(t * 5 + y))));
        }
    }
}

// ------------------------------------------------------------ شخصيات
static Texture2D gEn[10];
static void loadEnemySprites() {
    const unsigned char* D[10] = {ESPR0, ESPR1, ESPR2, ESPR3, ESPR4, ESPR5, ESPR6, ESPR7, ESPR7, ESPR5};   // البوسان: صورة العين وصورة التجربة الأصليتان
    const int Wd[10] = {ESPR0_W, ESPR1_W, ESPR2_W, ESPR3_W, ESPR4_W, ESPR5_W, ESPR6_W, ESPR7_W, ESPR7_W, ESPR5_W};
    const int Ht[10] = {ESPR0_H, ESPR1_H, ESPR2_H, ESPR3_H, ESPR4_H, ESPR5_H, ESPR6_H, ESPR7_H, ESPR7_H, ESPR5_H};
    static std::vector<unsigned char> store[10];
    for (int i = 0; i < 10; i++) {
        // الرسوم داكنة أصلاً: نضيف حدّاً فاتحاً بسمك بكسل وإضاءة خفيفة كي تظهر على الخلفية الداكنة
        int w = Wd[i], h = Ht[i], W2 = w + 2, H2 = h + 2;
        std::vector<unsigned char>& o = store[i]; o.assign((size_t)W2 * H2 * 4, 0);
        auto A = [&](int x, int y) -> int { return (x < 0 || y < 0 || x >= w || y >= h) ? 0 : D[i][(y * w + x) * 4 + 3]; };
        for (int y = -1; y <= h; y++) for (int x = -1; x <= w; x++) {
            unsigned char* q = &o[((y + 1) * W2 + (x + 1)) * 4];
            if (A(x, y) > 40) {
                const unsigned char* s = &D[i][(y * w + x) * 4];
                for (int k = 0; k < 3; k++) q[k] = (unsigned char)std::min(255, (int)(s[k] * 1.45f) + 14);
                q[3] = 255;
            } else if (A(x - 1, y) > 40 || A(x + 1, y) > 40 || A(x, y - 1) > 40 || A(x, y + 1) > 40) {
                q[0] = 150; q[1] = 70; q[2] = 84; q[3] = 235;
            }
        }
        Image img{(void*)o.data(), W2, H2, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
        gEn[i] = LoadTextureFromImage(img); SetTextureFilter(gEn[i], TEXTURE_FILTER_POINT);
    }
}
struct PRect { float x, y, w, h; bool ok; };
// 0 رأس، 1 ذراع خلفي، 2 ذراع أمامي، 3 ساق خلفية، 4 ساق أمامية، 5 جذع
static void partRects(Kind k, int tw, int th, PRect o[6], V2 pv[6]) {
    const PartInfo& P = PINFO[k];
    float hh = std::floor(P.hf * th + .5f), lh = std::floor(P.lf * th + .5f);
    float my0 = hh, my1 = (float)th - lh, half = std::floor(tw / 2.f);
    float ab = std::floor(P.ab * tw + .5f), af = std::floor(P.af * tw + .5f);
    o[0] = {0, 0, (float)tw, hh, hh > 0};
    o[1] = {0, my0, ab, my1 - my0, ab > 0};
    o[2] = {tw - af, my0, af, my1 - my0, af > 0};
    o[3] = {0, my1, half, lh, lh > 0};
    o[4] = {half, my1, tw - half, lh, lh > 0};
    o[5] = {ab, my0, tw - af - ab, my1 - my0, true};
    pv[0] = V2(tw * 0.5f, hh);
    pv[1] = V2(o[1].x + o[1].w * 0.5f, my0 + 2); pv[2] = V2(o[2].x + o[2].w * 0.5f, my0 + 2);
    pv[3] = V2(o[3].x + o[3].w * 0.5f, my1); pv[4] = V2(o[4].x + o[4].w * 0.5f, my1);
    pv[5] = V2(o[5].x + o[5].w * 0.5f, o[5].y + o[5].h * 0.5f);
}
static const uint8_t PBIT[6] = {P_HEAD, P_ARM_B, P_ARM_F, P_LEG_B, P_LEG_F, 0};

// زوايا الأجزاء (موجب = الطرف للأمام)
static void limbAngles(const Body& b, float t, float ang[5], float& bob, float& lean) {
    lean = 0;
    for (int i = 0; i < 5; i++) ang[i] = 0;
    bool dead = b.st == B_DEAD, air = b.st == B_THROWN || b.st == B_HELD, fly = info(b.kind).flying;
    bool flee = b.st == B_FLEE;
    bool moving = b.grounded > 0 && std::fabs(b.vel.x) > 6.f;
    float ph = t * (flee ? 18.f : (b.kind == MUTANT && b.phase == 2 ? 16.f : (b.kind == EXPERIMENT ? 13.f : 9.f))) + b.pos.x * 0.3f;
    float sw = std::sin(ph), spd = clampf(std::fabs(b.vel.x) / 40.f, 0.35f, 1.f);
    bob = std::sin(t * 2.f + b.home.x) * 0.4f;
    float mob = 1.f;  // الساق المفقودة لا تتأرجح
    if (dead) { ang[0] = 0.35f; ang[1] = 0.55f; ang[2] = -0.3f; ang[3] = 0.25f; ang[4] = -0.25f; bob = 0; return; }
    if (air) { for (int i = 0; i < 5; i++) ang[i] = 0.9f * std::sin(t * 14.f + i * 1.7f); return; }
    if (fly) {
        float fl = std::sin(t * 14.f + b.home.x);
        { ang[1] = 0.55f + 0.5f * fl; ang[2] = 0.55f - 0.5f * fl; }
        bob = std::sin(t * 4.f + b.home.x) * 1.5f; return;
    }
    const KindInfo& KK = info(b.kind);
    bool inAir = b.grounded <= 0 && b.st != B_HELD;
    if (inAir) {   // قفز/سقوط: الركبتان تنثنيان صعوداً وتتباعدان هبوطاً، والذراعان ترتفعان
        bool up = b.vel.y < -20.f;
        ang[3] = up ? 0.9f : -0.5f; ang[4] = up ? 0.4f : 0.7f;
        ang[1] = up ? 1.6f : 0.6f; ang[2] = up ? 1.8f : 0.9f; ang[0] = up ? -0.1f : 0.15f; bob = up ? -1.f : 0.f;
        lean = up ? 0.1f : -0.05f;
    } else if (moving) {
        lean = clampf(std::fabs(b.vel.x) / 120.f, 0.f, 0.14f);
        ang[3] = sw * 0.75f * spd * mob; ang[4] = -sw * 0.75f * spd * mob;
        ang[1] = -sw * 0.6f * spd; ang[2] = sw * 0.6f * spd;
        ang[0] = 0.08f * std::sin(ph * 2.f);
        bob = -std::fabs(sw) * 1.3f * spd;
        if (b.kind == SPIDER) { ang[3] = std::sin(ph * 1.6f) * 0.45f; ang[4] = -std::sin(ph * 1.6f) * 0.45f; }
    } else {
        ang[1] = 0.1f * std::sin(t * 2.f + b.home.x); ang[2] = -ang[1]; ang[0] = 0.05f * std::sin(t * 1.5f);
    }
    if (flee) { ang[1] = 2.3f + 0.3f * std::sin(t * 22.f); ang[2] = 2.6f - 0.3f * std::sin(t * 22.f); }
    if (KK.melee > 0 && b.st != B_FLEE) {
        float dd = len(W.pos - b.pos);
        if (b.hitCd > 0.45f) { float k = (b.hitCd - 0.45f) / 0.25f; ang[1] = ang[2] = 2.0f * k + 0.3f; ang[0] = 0.35f; lean = 0.3f * k; }     // ضربة
        else if (b.hitCd <= 0 && dd < b.r + W.R + 22.f && W.state == 0) { ang[1] = ang[2] = -0.7f + 0.1f * std::sin(t * 25.f); ang[0] = -0.2f; lean = -0.12f; }   // تحضير
    }
    bool gun = b.kind == SOLDIER || b.kind == HEAVY;
    if (gun && (b.shootT < 0.5f || b.shots > 0 || b.kind == SOLDIER)) { ang[2] = 1.45f + 0.1f * std::sin(t * 3.f); ang[1] = 0.8f; }
    if (b.kind == MUTANT) {
        if (b.phase == 1) { ang[1] = ang[2] = 2.5f + 0.15f * std::sin(t * 30.f); ang[0] = -0.25f; }
        else if (b.phase == 2) { ang[2] = 1.3f; ang[1] = 1.0f; ang[0] = 0.3f; }
    }
    if (b.kind == SPIDER && b.grounded <= 0) { ang[3] = 0.8f; ang[4] = -0.8f; }
    if (b.kind == EXPERIMENT && !moving) { ang[1] = 0.3f * std::sin(t * 5.f + b.pos.x); ang[2] = -ang[1]; }
    if (b.flash > 0.f) { float k = clampf(b.flash / 0.15f, 0.f, 1.f); ang[0] = -0.45f * k; ang[1] += 0.9f * k; ang[2] += 0.7f * k; lean = -0.22f * k; }   // ارتداد الضربة
    if (b.stun > 0.f && b.kind != MUTANT) { ang[0] = 0.4f; ang[1] = ang[2] = 0.3f * std::sin(t * 14.f); lean = 0.08f * std::sin(t * 9.f); }               // دوار
    if (fly) lean = clampf(b.vel.x * 0.004f, -0.3f, 0.3f);
}

static void drawEnemy(const Body& b, float ox, float oy, float t, float scale = -1.f) {
    static const float baseR[KIND_COUNT] = {5, 6, 9, 6, 8, 7, 16, 10, 10, 7, 7};
    const float SC = scale > 0 ? scale : (info(b.kind).boss ? info(b.kind).r / baseR[b.kind] : 1.f);
    int si = (int)b.kind; if (si > 9) return;
    const Texture2D& tx = gEn[si];
    Vector2 c = P(b.pos, ox, oy);
    bool dead = b.st == B_DEAD, air = b.st == B_THROWN || b.st == B_HELD;
    float a = (dead || air) ? b.angle : 0.f;
    bool fly = info(b.kind).flying && !dead && !air;
    float tw = (float)tx.width, th = (float)tx.height;
    float dirv = b.face >= 0 ? 1.f : -1.f;
    PRect R6[6]; V2 pv[6]; partRects(b.kind, tx.width, tx.height, R6, pv);
    float ang[5], bob, lean; limbAngles(b, t, ang, bob, lean);
    if (!dead && !air) a += lean * (b.face >= 0 ? 1.f : -1.f);
    const PartInfo& PIr = PINFO[b.kind];
    int legsLost = ((b.lost & P_LEG_B) ? 1 : 0) + ((b.lost & P_LEG_F) ? 1 : 0);
    float drop = (PIr.lf > 0 && !dead) ? legsLost * PIr.lf * th * 0.22f : 0.f;
    if (PIr.lf > 0 && legsLost == 2) { ang[1] = 1.2f; ang[2] = 1.5f; }       // يزحف بذراعيه
    // نقطة الأصل: القاعدة عند أسفل الدائرة
    float ax0 = tw * 0.5f, ay0 = th - 1.f - b.r;
    Color tint = WHITE;
    if (dead) tint = C(170, 130, 130);
    if (b.flash > 0) tint = C(255, 140, 140);
    if (b.kind == MUTANT && b.phase == 2 && !dead) tint = C(255, 190, 150);
    float shx = (b.kind == MUTANT && b.phase == 1) ? ((std::fmod(t * 40.f, 2.f) < 1.f) ? 1.f : -1.f) : 0.f;
    Vector2 cc{c.x + shx, c.y + bob + drop};
    auto drawPart = [&](int pi) {
        const PRect& r = R6[pi]; if (!r.ok || r.w <= 0 || r.h <= 0) return;
        if (PBIT[pi] && (b.lost & PBIT[pi])) return;
        float ap = pi == 5 ? 0.f : ang[pi];
        V2 loc((pv[pi].x - ax0) * dirv * SC, (pv[pi].y - ay0) * SC);
        V2 w = rot(loc, a);
        Rectangle src = {r.x, r.y, dirv > 0 ? r.w : -r.w, r.h};
        float ox2 = pv[pi].x - r.x; if (dirv < 0) ox2 = r.w - ox2;
        Rectangle dst = {std::floor(cc.x + w.x + 0.5f), std::floor(cc.y + w.y + 0.5f), std::floor(r.w * SC + 0.5f), std::floor(r.h * SC + 0.5f)};
        DrawTexturePro(tx, src, dst, Vector2{ox2 * SC, (pv[pi].y - r.y) * SC}, (a - ap * dirv) * 57.2958f, tint);
    };
    drawPart(1); drawPart(3); drawPart(5); drawPart(0); drawPart(4); drawPart(2);
    if (b.st == B_FLEE) { DrawRectangle((int)c.x - 1, (int)c.y - (int)(th * SC) + 2, 2, 4, C(255, 220, 60)); DrawRectangle((int)c.x - 1, (int)c.y - (int)(th * SC) + 8, 2, 1, C(255, 220, 60)); }
    if (!dead && !info(b.kind).boss && b.hp < b.maxHp && b.kind != BARREL) {
        int bw = 16, bx = (int)c.x - bw / 2, by = (int)(c.y - b.r - th * SC * 0.5f - 4);
        DrawRectangle(bx - 1, by - 1, bw + 2, 4, C(10, 4, 6)); DrawRectangle(bx, by, (int)(bw * clampf(b.hp / b.maxHp, 0, 1)), 2, C(240, 60, 60));
    }
}
static void drawLimbs(float ox, float oy) {
    for (auto& l : W.limbs) {
        int si = (int)l.kind; if (si > 9) continue;
        const Texture2D& tx = gEn[si];
        PRect R6[6]; V2 pv[6]; partRects(l.kind, tx.width, tx.height, R6, pv);
        int pi = l.part == P_HEAD ? 0 : l.part == P_ARM_B ? 1 : l.part == P_ARM_F ? 2 : l.part == P_LEG_B ? 3 : 4;
        const PRect& r = R6[pi]; if (r.w <= 0 || r.h <= 0) continue;
        float dirv = l.face >= 0 ? 1.f : -1.f;
        Vector2 c = P(l.p, ox, oy);
        Rectangle src = {r.x, r.y, dirv > 0 ? r.w : -r.w, r.h};
        DrawTexturePro(tx, src, Rectangle{c.x, c.y, r.w, r.h}, Vector2{r.w * 0.5f, r.h * 0.5f}, l.a * 57.2958f, C(200, 150, 150));
    }
}
static void drawSlash(float ox, float oy) {
    if (W.atkT <= 0) return;
    float fr = W.atkT / 0.2f, an = std::atan2(W.atkDir.y, W.atkDir.x), rad = W.R + 26.f + W.level;
    float pr = 1.f - fr;
    for (int k = 0; k < 9; k++) {
        float a0 = an + (pr - 0.5f) * 1.7f - 0.9f + k * 0.2f, a1 = a0 + 0.2f;
        Vector2 p0{(float)(W.pos.x - ox + std::cos(a0) * rad), (float)(W.pos.y - oy + std::sin(a0) * rad)};
        Vector2 p1{(float)(W.pos.x - ox + std::cos(a1) * rad), (float)(W.pos.y - oy + std::sin(a1) * rad)};
        DrawLineEx(p0, p1, 1.f + k * 0.35f, C(255, 200, 210, (int)(200 * fr * (0.3f + k / 9.f))));
    }
}
static void drawBarrel(const Body& b, float ox, float oy) {
    Vector2 c = P(b.pos, ox, oy);
    DrawRectanglePro(Rectangle{c.x, c.y, 11, 14}, Vector2{5.5f, 7}, b.angle * 57.2958f, C(150, 30, 30));
    DrawRectanglePro(Rectangle{c.x, c.y, 11, 4}, Vector2{5.5f, 2}, b.angle * 57.2958f, C(240, 200, 40));
    DrawRectanglePro(Rectangle{c.x, c.y - 5, 11, 2}, Vector2{5.5f, 1}, b.angle * 57.2958f, C(70, 14, 14));
}

static void drawAimUI(float ox, float oy, float t) {
    // حلقة خفيفة على أطراف المجسات القابلة للسحب
    for (int i = 0; i < W.nT; i++) {
        Vector2 tp = P(W.t[i].p[Tentacle::N], ox, oy);
        bool sel = (W.aimOn && W.manualIdx == i), held = W.held >= 0 && W.heldArm == i;
        DrawCircleLines((int)tp.x, (int)tp.y, 6.f + (sel ? 2.f + std::sin(t * 12.f) : 0.f), sel ? C(255, 255, 255, 230) : C(255, 160, 170, held ? 150 : 60));
    }
    if (W.aimOn) {
        Vector2 a = P(W.aim, ox, oy);
        DrawCircleLines((int)a.x, (int)a.y, 9.f, C(255, 255, 255, 140));
        DrawRectangle((int)a.x - 1, (int)a.y - 1, 3, 3, C(255, 255, 255, 220));
        Vector2 r = P(W.rootPos(), ox, oy);
        for (int k = 1; k < 7; k++) { float f = k / 7.f; DrawRectangle((int)(r.x + (a.x - r.x) * f), (int)(r.y + (a.y - r.y) * f), 1, 1, C(255, 255, 255, 90)); }
    }
}
static Texture2D gSpr[3];
static void loadSprites() {
    const unsigned char* d[3] = {SPR0, SPR1, SPR2}; int w[3] = {SPR0_W, SPR1_W, SPR2_W}, h[3] = {SPR0_H, SPR1_H, SPR2_H};
    for (int i = 0; i < 3; i++) {
        Image img; img.data = (void*)d[i]; img.width = w[i]; img.height = h[i]; img.mipmaps = 1; img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        gSpr[i] = LoadTextureFromImage(img); SetTextureFilter(gSpr[i], TEXTURE_FILTER_POINT);
    }
}

static void drawPlayer(float ox, float oy, float t) {
    (void)t;
    bool rage = W.rageT > 0;
    Color fill = rage ? C(255, 50, 120) : C(214, 16, 32), shade = rage ? C(150, 10, 70) : C(120, 6, 18), hi = C(255, 96, 104), line = C(22, 0, 6);
    // All tendrils are real physics chains: thin, slightly wavy, dark outline.
    // The wiggle fades to zero at the tip so a gripped tip never leaves its anchor.
    for (int i = 0; i < (W.morph == 0 ? W.nT : 0); i++) {      // الأشكال المتحوّلة بلا مجسات
        const Tentacle& tt = W.t[i];
        float px[Tentacle::N + 1], py[Tentacle::N + 1], qx[3 * Tentacle::N + 2], qy[3 * Tentacle::N + 2], fr[3 * Tentacle::N + 2];
        for (int j = 0; j <= Tentacle::N; j++) { px[j] = tt.p[j].x; py[j] = tt.p[j].y; }
        int m = tendrilPath(px, py, Tentacle::N, t, i, qx, qy, fr);
        for (int pass = 0; pass < 2; pass++) for (int j = 0; j + 1 < m; j++) {
            float th = 1.0f + 0.9f * (1.f - fr[j]);
            Vector2 a = P(V2(qx[j], qy[j]), ox, oy), b = P(V2(qx[j + 1], qy[j + 1]), ox, oy);
            if (pass == 0) DrawLineEx(a, b, th + 2.f, line);
            else {   // dark red at the root, lighter towards the tip
                float k = fr[j] * fr[j];
                Color base = ((j / 3) & 1) ? shade : fill;
                Color col = C((unsigned char)(base.r + (250 - base.r) * k), (unsigned char)(base.g + (80 - base.g) * k), (unsigned char)(base.b + (92 - base.b) * k));
                DrawLineEx(a, b, th, col);
            }
        }
        if (tt.pinned) { Vector2 tip = P(tt.p[Tentacle::N], ox, oy); DrawCircle((int)tip.x, (int)tip.y, 1.f, C(255, 255, 255)); }
    }
    // الجسم: الشكل حسب التطور
    int f = W.form();
    static const float Rref[3] = {12.f, 15.2f, 17.3f};
    float s = W.R / Rref[f];
    float sw = (float)gSpr[f].width * s, sh = (float)gSpr[f].height * s;
    Vector2 c = P(W.pos, ox, oy);
    Rectangle src = {0, 0, W.facing >= 0 ? (float)gSpr[f].width : -(float)gSpr[f].width, (float)gSpr[f].height};
    // حركة: تنفس + انضغاط عند الهبوط + تمدد بالقفز + ميلان مع السرعة
    float breathe = std::sin(t * 3.2f) * 0.03f + std::sin(W.stepPhase * 3.14f) * 0.025f * clampf(std::fabs(W.vel.x) / 60.f, 0, 1);
    float sy = 1.f + breathe - W.landSquash * 0.22f + clampf(-W.vel.y / 700.f, 0.f, 0.15f);
    float sx = 1.f - breathe * 0.6f + W.landSquash * 0.18f - clampf(-W.vel.y / 700.f, 0.f, 0.15f) * 0.5f;
    if (W.dashT > 0) { sx *= 1.28f; sy *= 0.82f; }                                   // اندفاع: تمدد أفقي
    if (W.atkT > 0) { float k = W.atkT / 0.2f; float ex = (k > 0.7f) ? -0.12f : 0.14f; sx *= 1.f + ex * std::fabs(W.atkDir.x); sy *= 1.f - ex * 0.6f * std::fabs(W.atkDir.x) + 0.1f * std::fabs(W.atkDir.y) * (k < 0.7f); }
    float tilt = clampf(W.vel.x * 0.0016f, -0.22f, 0.22f) + clampf(W.vel.y * 0.0004f, -0.1f, 0.1f) * W.facing;
    float dw = std::floor(sw * sx + 0.5f), dh = std::floor(sh * sy + 0.5f);
    Rectangle dst = {std::floor(c.x + 0.5f), std::floor(c.y + W.R + 1.f + 0.5f), dw, dh};
    Color tint = WHITE;
    if (rage) tint = C(255, 120, 190);
    if (W.hurt > 0) tint = C(255, 150, 150);
    if (W.morph > 0) {      // شكل التحوّل: صورة الوحش كاملة (بلا تقطيع) بحركة جسم كامل: مشي، قفز، ضربة، تحليق، دوران
        static const int msi[4] = {0, 9, 6, 8};           // رسم التجربة / المتحوّل / العين
        static const float bR[4] = {1, 7.f, 16.f, 10.f};
        const Texture2D& MT = gEn[msi[W.morph]]; float k = W.R / bR[W.morph];
        float mw = (float)MT.width * k, mh = (float)MT.height * k;
        bool eyeF = W.morph == 3, run = (W.onGround || eyeF) && std::fabs(W.vel.x) > 8.f;
        float ph = W.stepPhase * 3.14159f;
        float bob = 0, ssx = 1, ssy = 1, rot = 0;
        if (eyeF) {
            bob = std::sin(t * 3.f) * 2.5f; ssy += std::sin(t * 6.f) * 0.025f; ssx -= std::sin(t * 6.f) * 0.025f;
            rot = clampf(W.vel.x * 0.004f, -0.35f, 0.35f) * (W.facing >= 0 ? 1.f : 1.f);
            if (W.spinT > 0) rot = W.spinAng;
        } else {
            if (run) { bob = -std::fabs(std::sin(ph)) * 2.6f; ssy += 0.05f * std::sin(ph * 2.f); ssx -= 0.04f * std::sin(ph * 2.f); rot = clampf(std::fabs(W.vel.x) * 0.0016f, 0.f, 0.14f) * W.facing; }
            else { float br = std::sin(t * 2.4f) * 0.022f; ssy += br; ssx -= br * 0.6f; }
            if (!W.onGround) { float st = clampf(-W.vel.y / 500.f, -0.12f, 0.16f); ssy += st; ssx -= st * 0.6f; }
            ssy -= W.landSquash * 0.2f; ssx += W.landSquash * 0.16f;
            if (W.atkT > 0) { float a2 = W.atkT / 0.2f; ssx += (a2 > 0.7f ? -0.1f : 0.16f) * std::fabs(W.atkDir.x); rot += W.facing * (a2 > 0.7f ? -0.12f : 0.2f) * std::fabs(W.atkDir.x); }
            if (W.dashT > 0) { ssx *= 1.22f; ssy *= 0.86f; rot = W.facing * 0.3f; }
        }
        float dw = std::floor(mw * ssx + 0.5f), dh = std::floor(mh * ssy + 0.5f);
        Rectangle msrc = {0, 0, W.facing >= 0 ? (float)MT.width : -(float)MT.width, (float)MT.height};
        Color mt = W.hurt > 0 ? C(255, 150, 150) : ((W.rageT > 0 || W.hasteT > 0) ? C(255, 215, 225) : WHITE);
        if (eyeF) DrawTexturePro(MT, msrc, Rectangle{std::floor(c.x + 0.5f), std::floor(c.y + bob + 0.5f), dw, dh}, Vector2{dw * 0.5f, dh * 0.5f}, rot * 57.2958f, mt);
        else DrawTexturePro(MT, msrc, Rectangle{std::floor(c.x + 0.5f), std::floor(c.y + W.R + 1.f + bob + 0.5f), dw, dh}, Vector2{dw * 0.5f, dh}, rot * 57.2958f, mt);
        if (W.morphFlash > 0) DrawCircleGradient((int)c.x, (int)c.y, 30 + (int)(W.morphFlash * 40), C(255, 255, 255, (int)(150 * W.morphFlash)), C(255, 60, 60, 0));
        if (W.spinT > 0) {
            for (int q = 0; q < 6; q++) { float aa = W.spinAng + q * 1.0472f; float r0 = W.R + 4, r1 = W.R + 26;
                DrawLineEx(Vector2{c.x + std::cos(aa) * r0, c.y + std::sin(aa) * r0}, Vector2{c.x + std::cos(aa) * r1, c.y + std::sin(aa) * r1}, 2.f, C(255, 235, 240, 220));
                DrawLineEx(Vector2{c.x + std::cos(aa) * r1, c.y + std::sin(aa) * r1}, Vector2{c.x + std::cos(aa + 0.35f) * (r1 - 5), c.y + std::sin(aa + 0.35f) * (r1 - 5)}, 2.f, C(255, 90, 110, 200)); }
            DrawCircleLines((int)c.x, (int)c.y, W.R + 26.f, C(255, 90, 110, 120));
        }
        return;
    }
    (void)src; (void)dst; (void)tilt; (void)dw; (void)dh; (void)tint; (void)f;
    {   // the base form is a procedural crimson mass, small at first and growing with food
        BlobInput bi{W.pos.x, W.pos.y, W.R, t, (float)W.facing, W.vel.x, W.vel.y, W.landSquash, W.stepPhase,
                     (W.reach - World::REACH_BASE) / (World::REACH_MAX - World::REACH_BASE)};
        BlobCircle bc[BLOB_MAX]; int n = buildBlob(bi, bc, BLOB_MAX);
        for (int i = 0; i < W.nT; i++) { V2 r = W.rootFor(i); if (n + 2 <= BLOB_MAX) { bc[n++] = BlobCircle{r.x, r.y, 3.4f, 0}; bc[n++] = BlobCircle{r.x, r.y, 2.4f, 1}; } }   // visible root bulge: each tendril grows out of the core
        Color pal[5] = {line, shade, fill, hi, C(70, 0, 10)};
        if (W.hurt > 0) { pal[2] = C(255, 120, 120); }
        for (int layer = 0; layer < 5; layer++) for (int k = 0; k < n; k++) if (bc[k].layer == layer) {
            Vector2 q = P(V2(bc[k].x, bc[k].y), ox, oy);
            DrawCircle((int)std::floor(q.x + 0.5f), (int)std::floor(q.y + 0.5f), bc[k].r, pal[layer]);
        }
    }
}

// ------------------------------------------------------------ إضاءة وتأثيرات
static void drawLights(float ox, float oy, float t) {
    BeginBlendMode(BLEND_ADDITIVE);
    for (int ri = 0; ri < NROOMS; ri++) {
        const RoomDef& R = ROOMS[ri]; if (R.type == 'D') continue;
        int cy = R.y0 * TILE + 2 - (int)oy;
        if (cy < -60 || cy > VH + 60) continue;
        for (int x = R.x0 + 4; x < R.x1; x += 9) {
            float lx = x * TILE + 8 - ox; if (lx < -80 || lx > VW + 80) continue;
            int a = 38 + (int)(14 * std::sin(t * 4 + x + ri));
            DrawRectangle((int)lx - 10, cy, 20, 3, C(255, 40, 60, 160));
            DrawCircleGradient((int)lx, cy + 2, 46, C(255, 30, 50, a), C(0, 0, 0, 0));
        }
    }
    DrawCircleGradient((int)(W.pos.x - ox), (int)(W.pos.y - oy), 60 + (W.rageT > 0 ? 20 : 0), C(255, 30, 50, 46), C(0, 0, 0, 0));
    for (auto& b : W.bodies) if (b.kind == BARREL && b.alive) DrawCircleGradient((int)(b.pos.x - ox), (int)(b.pos.y - oy), 16, C(255, 120, 30, 40), C(0, 0, 0, 0));
    // باب الخروج
    float dx = 2 * TILE + 26.f + 40.f - ox;
    DrawCircleGradient((int)dx, (int)(127 * TILE - 40 - oy), 70, C(40, 255, 120, 40 + (int)(14 * std::sin(t * 3))), C(0, 0, 0, 0));
    EndBlendMode();
}
static void drawParticles(float ox, float oy) {
    for (auto& p : W.parts) {
        float f = p.life / p.max; int x = (int)std::floor(p.p.x - ox), y = (int)std::floor(p.p.y - oy);
        if (p.kind == 0) DrawRectangle(x, y, 2, 2, C(190, 10, 24, (int)(255 * std::min(1.f, f * 2))));
        else if (p.kind == 1) DrawRectangle(x, y, 2, 2, f > 0.5f ? C(255, 230, 120) : C(255, 90, 30, (int)(255 * f * 2)));
        else DrawRectangle(x, y, 3, 3, C(120, 100, 110, (int)(120 * f)));
    }
    for (auto& b : W.bullets) { int x = (int)(b.p.x - ox), y = (int)(b.p.y - oy); DrawRectangle(x - 1, y - 1, 3, 3, C(255, 240, 140)); DrawRectangle(x - 2, y - 2, 5, 5, C(255, 120, 60, 90)); }
}
static void drawExit(float ox, float oy, float t) {
    int x = (int)(2 * TILE + 40 - ox), by = (int)(127 * TILE - oy);
    DrawRectangle(x, by - 80, 56, 80, C(20, 46, 34)); DrawRectangle(x + 6, by - 74, 44, 74, C(30, 110, 70));
    DrawRectangle(x + 6, by - 74, 44, 4, C(120, 255, 170)); DrawRectangle(x + 24, by - 74, 8, 74, C(14, 60, 40));
    DrawRectangle(x + 14, by - 92, 28, 10, C(30, 255, 120, 180 + (int)(60 * std::sin(t * 4))));
    DrawText("EXIT", x + 17, by - 91, 8, C(10, 40, 20));
}

static void drawBossBar() {
    const Body* bb = nullptr; float bd = 1e9f;
    for (auto& b : W.bodies) if (b.alive && info(b.kind).boss && b.st != B_DEAD) { float d = len(b.pos - W.pos); if (d < 330.f && std::fabs(b.pos.y - W.pos.y) < 110.f && d < bd) { bd = d; bb = &b; } }
    if (!bb) return;
    const char* nm = KIND_NAME[bb->kind]; int tw = MeasureText(nm, 10);
    int x = VW / 2 - 90, y = 40;
    DrawRectangle(x - 2, y - 2, 184, 14, C(10, 4, 6, 200));
    DrawRectangle(x, y, 180, 10, C(60, 10, 16));
    float fr = clampf(bb->hp / bb->maxHp, 0, 1);
    DrawRectangle(x, y, (int)(180 * fr), 10, fr <= 0.3f ? C(255, 200, 60) : C(200, 30, 50));
    DrawRectangle(x + (int)(180 * 0.3f), y, 1, 10, C(255, 255, 255, 120));
    DrawText(nm, VW / 2 - tw / 2, y - 12, 10, C(255, 220, 220));
    if (fr <= 0.3f) DrawText("GRAB IT!", VW / 2 - 20, y + 13, 10, C(255, 220, 80));
}

// ------------------------------------------------------------ واجهة
static void drawRoundBtn(const Btn& b, const char* label, float cdFrac, bool enabled, bool down, Color tint) {
    int x = (int)b.x, y = (int)b.y, r = (int)b.r;
    DrawCircle(x, y, (float)r, C(10, 4, 6, 150));
    if (cdFrac > 0) DrawCircle(x, y, (float)r * cdFrac, C(255, 255, 255, 40));
    DrawCircleLines(x, y, (float)r, enabled ? (down ? C(255, 255, 255, 230) : tint) : C(90, 90, 100, 120));
    DrawCircleLines(x, y, (float)r - 1, enabled ? C(tint.r, tint.g, tint.b, 80) : C(60, 60, 70, 60));
    if (label) { int w = MeasureText(label, 10); DrawText(label, x - w / 2, y - 5, 10, enabled ? C(255, 220, 220) : C(120, 120, 130)); }
}
static void drawHUD(bool joyOn, Vector2 joyV, const bool* down, float t) {
    // بورتريه + صحة
    DrawCircle(30, 30, 24, C(20, 6, 10)); DrawCircle(30, 30, 20, C(200, 12, 28)); DrawCircle(24, 24, 5, C(255, 90, 100));
    DrawCircle(36, 30, 8, C(250, 245, 245)); DrawCircle(38, 30, 4, C(10, 4, 6));
    DrawCircleLines(30, 30, 24, C(110, 40, 50));
    DrawRectangle(60, 14, 170, 14, C(28, 8, 12)); DrawRectangle(62, 16, 166, 10, C(70, 10, 16));
    int hw = (int)(166 * clampf(W.hp / W.maxHp, 0, 1));
    DrawRectangle(62, 16, hw, 10, W.hurt > 0 ? C(255, 200, 200) : C(240, 20, 40)); DrawRectangle(62, 16, hw, 3, C(255, 110, 120));
    char buf[64]; std::snprintf(buf, sizeof buf, "Lv.%d", W.level); DrawText(buf, 62, 32, 10, C(240, 220, 220));
    std::snprintf(buf, sizeof buf, "EATEN %d", W.eaten); DrawText(buf, 110, 32, 10, C(200, 120, 130));
    if (W.rageT > 0) DrawText("RAGE", 170, 32, 10, C(255, 80, 140));
    std::snprintf(buf, sizeof buf, "BOSS %d/3", W.bossesDown); DrawText(buf, 62, 44, 10, C(255, 190, 80));
    std::snprintf(buf, sizeof buf, "BEST Lv.%d", W.save.bestLevel); DrawText(buf, 136, 44, 10, C(170, 150, 165));
    // عداد التهام
    DrawCircle(400, 20, 5, C(230, 220, 230)); DrawRectangle(394, 26, 12, 8, C(230, 220, 230));
    std::snprintf(buf, sizeof buf, "%d", W.eaten); DrawText(buf, 414, 15, 14, C(240, 230, 235));
    // ترس
    DrawCircle((int)B_GEAR.x, (int)B_GEAR.y, 11, C(220, 220, 225)); DrawCircle((int)B_GEAR.x, (int)B_GEAR.y, 5, C(20, 8, 12));
    for (int k = 0; k < 8; k++) { float a = k * 0.7854f; DrawRectangle((int)(B_GEAR.x + std::cos(a) * 11) - 2, (int)(B_GEAR.y + std::sin(a) * 11) - 2, 4, 4, C(220, 220, 225)); }
    // عصا التحكم
    DrawCircleLines((int)JOY.x, (int)JOY.y, JOY.r + 2, C(150, 150, 160, 160)); DrawCircle((int)JOY.x, (int)JOY.y, JOY.r, C(10, 4, 6, 90));
    DrawTriangle(Vector2{JOY.x, JOY.y - 28}, Vector2{JOY.x - 6, JOY.y - 20}, Vector2{JOY.x + 6, JOY.y - 20}, C(180, 180, 190, 190));
    DrawTriangle(Vector2{JOY.x, JOY.y + 28}, Vector2{JOY.x + 6, JOY.y + 20}, Vector2{JOY.x - 6, JOY.y + 20}, C(180, 180, 190, 190));
    DrawTriangle(Vector2{JOY.x - 28, JOY.y}, Vector2{JOY.x - 20, JOY.y + 6}, Vector2{JOY.x - 20, JOY.y - 6}, C(180, 180, 190, 190));
    DrawTriangle(Vector2{JOY.x + 28, JOY.y}, Vector2{JOY.x + 20, JOY.y - 6}, Vector2{JOY.x + 20, JOY.y + 6}, C(180, 180, 190, 190));
    DrawRectangle((int)(JOY.x + joyV.x * 18) - 10, (int)(JOY.y + joyV.y * 18) - 10, 20, 20, joyOn ? C(220, 220, 230, 230) : C(150, 150, 160, 200));
    // أزرار
    drawRoundBtn(B_JUMP, nullptr, 0, true, down[0], C(200, 200, 210));
    DrawTriangle(Vector2{B_JUMP.x, B_JUMP.y - 14}, Vector2{B_JUMP.x - 12, B_JUMP.y + 2}, Vector2{B_JUMP.x + 12, B_JUMP.y + 2}, C(210, 210, 220));
    DrawRectangle((int)B_JUMP.x - 4, (int)B_JUMP.y + 1, 8, 12, C(210, 210, 220));
    drawRoundBtn(B_GRAB, W.held >= 0 ? "THROW" : "GRAB", 0, true, down[1], C(240, 120, 60));
    drawRoundBtn(B_ATK, "HIT", W.cdAtk > 0 ? W.cdAtk / 0.38f : 0.f, true, down[6], C(255, 170, 70));
    if (W.unlocked) { static const char* fn[4] = {"FORM", "SLIM", "MUSCLE", "EYE"}; drawRoundBtn(B_FORM, fn[W.morph], 0, true, down[7], C(255, 220, 90)); }
    drawRoundBtn(B_EAT, "EAT", 0, W.held >= 0, down[2], C(255, 60, 80));
    const char* nm[3] = {"1", "2", "3"}; float cdv[3] = {W.cdDash, W.cdShock, W.cdRage}, mx[3] = {W.morph ? W.M_DASHCD[W.morph] : W.maxDash, W.morph == 0 ? W.maxShock : W.M_CD2[W.morph], W.morph == 0 ? W.maxRage : W.M_CD3[W.morph]};
    for (int i = 0; i < 3; i++) {
        bool en = W.has(i + 1); float f = (en && cdv[i] > 0) ? cdv[i] / mx[i] : 0;
        drawRoundBtn(B_AB[i], nm[i], f, en && cdv[i] <= 0, down[3 + i], C(120, 200, 255));
        if (!en) DrawText("lock", (int)B_AB[i].x - 9, (int)B_AB[i].y + 15, 8, C(120, 120, 130));
        else if (cdv[i] > 0) { std::snprintf(buf, sizeof buf, "%.0f", cdv[i] + 0.49f); DrawText(buf, (int)B_AB[i].x - 3, (int)B_AB[i].y + 15, 8, C(200, 220, 255)); }
    }
    // رسالة
    if (W.msgT > 0 && !W.msg.empty()) {
        int w = MeasureText(W.msg.c_str(), 10); int a = (int)(255 * clampf(W.msgT, 0, 1));
        DrawRectangle(VW / 2 - w / 2 - 6, 56, w + 12, 16, C(0, 0, 0, a / 2)); DrawText(W.msg.c_str(), VW / 2 - w / 2, 59, 10, C(255, 230, 230, a));
    }
    if (W.levelFlash > 0) DrawRectangle(0, 0, VW, VH, C(255, 60, 80, (int)(70 * W.levelFlash / 1.5f)));
    if (W.state == 1) {
        DrawRectangle(0, 0, VW, VH, C(80, 0, 10, 120)); DrawText("SPECIMEN LOST", VW / 2 - 70, 110, 20, C(255, 80, 90));
        std::snprintf(buf, sizeof buf, "BEST Lv.%d  BOSSES %d/3  TAP TO RETRY", W.save.bestLevel, W.save.bestBosses);
        int w = MeasureText(buf, 10); DrawText(buf, VW / 2 - w / 2, 140, 10, C(255, 200, 200));
    }
    if (W.state == 2) {
        DrawRectangle(0, 0, VW, VH, C(0, 60, 30, 120)); DrawText("ESCAPED!", VW / 2 - 50, 110, 20, C(120, 255, 170));
        std::snprintf(buf, sizeof buf, "TIME %.1fs  BEST %.1fs  WINS %d", W.time, W.save.bestTime, W.save.wins);
        int w = MeasureText(buf, 10); DrawText(buf, VW / 2 - w / 2, 140, 10, C(200, 255, 220));
    }
}

int main() {
#if defined(PLATFORM_ANDROID)
    InitWindow(0, 0, "BIOMASS");
#else
    InitWindow(960, 540, "BIOMASS");
#endif
    SetTargetFPS(60);
    InitAudioDevice();
    RenderTexture2D rt = LoadRenderTexture(VW, VH);
    SetTextureFilter(rt.texture, TEXTURE_FILTER_POINT);
    loadSprites(); loadEnemySprites(); loadBackgrounds(); loadAudio();
    SaveData& save = W.save;
    loadSave(save);
    W.init(); snapCam();
#ifdef BM_SHOTS
    if (const char* e = std::getenv("BM_LEVEL")) { int L = std::atoi(e); for (int l = 2; l <= L; l++) W.setLevel(l); W.hp = W.maxHp; }
    if (const char* e = std::getenv("BM_POS")) { float px, py; if (std::sscanf(e, "%f,%f", &px, &py) == 2) { W.pos = V2(px * TILE, py * TILE); W.vel = V2(); snapCam(); } }
    if (const char* e = std::getenv("BM_MORPH")) { W.unlocked = 7; W.setMorph(std::atoi(e)); W.morphFlash = 0; if (std::getenv("BM_SPIN")) W.spinT = 99.f; }
    if (std::getenv("BM_DEMO")) {
        W.bodies.clear(); W.pos = V2(2300.f, 5 * 16.f); W.hp = W.maxHp = 1e6f; W.state = 0;
        const Kind ks[10] = {HUMAN, SOLDIER, HEAVY, SPIDER, EXPERIMENT, MUTANT, CONTAIN, ELITE, DRONE, EYE};
        for (int i = 0; i < 10; i++) { float x = 40.f + i * 44.f; if (ks[i] == DRONE || ks[i] == EYE) W.spawn(ks[i], x, 420.f); else W.spawn(ks[i], x, 480.f); }
        W.spawn(HUMAN, 20.f * 16, 480.f); W.spawn(HUMAN, 22.f * 16, 480.f); W.spawn(SOLDIER, 24.f * 16, 480.f);
        camX = 0; camY = 250; demoLock = true;
        if (std::getenv("BM_CUT")) {
            for (auto& b : W.bodies) if (b.pos.x > 20 * 16 - 10) { W.detach(b, V2(1, -0.6f), 260.f, 1 + (&b - &W.bodies[0]) % 3); if (b.hp > 0 && b.kind != MUTANT) W.damageBody(b, 1000, V2(1, -.4f), 200.f); }
            for (auto& b : W.bodies) if (b.kind == SOLDIER || b.kind == EXPERIMENT || b.kind == HEAVY) W.detach(b, V2(-1, -0.5f), 300.f, 2);
        }
    }
#endif
    bm::Buttons prevBtn;
    bool paused = false, prevGear = false;
    float deadT = 0;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        int sw = GetScreenWidth(), sh = GetScreenHeight();
        float sc = std::min(sw / (float)VW, sh / (float)VH); if (sc >= 1.f) sc = std::floor(sc);
        float offx = (sw - VW * sc) * 0.5f, offy = (sh - VH * sc) * 0.5f;

        // ----- إدخال: لمس (أو فأرة) + لوحة مفاتيح -----
        std::vector<Vector2> tps;
        for (int i = 0; i < GetTouchPointCount(); i++) { Vector2 p = GetTouchPosition(i); tps.push_back(Vector2{(p.x - offx) / sc, (p.y - offy) / sc}); }
        if (tps.empty() && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) { Vector2 p = GetMousePosition(); tps.push_back(Vector2{(p.x - offx) / sc, (p.y - offy) / sc}); }
        bm::Buttons now; bool gear = false;
        Input in; bool joyOn = false; Vector2 joyV{0, 0};
        bool aimFound = false; Vector2 aimV{0, 0};
        static int selIdx = -2; static bool wasAim = false;
        const float wox = std::floor(camX), woy = std::floor(camY);
        for (auto& p : tps) {
            if (inBtn(B_JUMP, p)) now.jump = true;
            if (inBtn(B_GRAB, p)) now.grab = true;
            if (inBtn(B_EAT, p)) now.eat = true;
            for (int i = 0; i < 3; i++) if (inBtn(B_AB[i], p, 4)) now.ab[i] = true;
            if (inBtn(B_ATK, p, 6)) now.atk = true;
            if (W.unlocked && inBtn(B_FORM, p, 4)) now.morph = true;
            if (inBtn(B_GEAR, p, 10)) gear = true;
            {   // لمس حر في العالم = تحريك المجسات
                bool onUI = (W.unlocked && inBtn(B_FORM, p, 4)) || inBtn(B_ATK, p, 6) || inBtn(B_JUMP, p) || inBtn(B_GRAB, p) || inBtn(B_EAT, p) || inBtn(B_GEAR, p, 10) || (p.x < 190 && p.y > 130);
                for (int i = 0; i < 3; i++) if (inBtn(B_AB[i], p, 4)) onUI = true;
                if (!onUI && !aimFound) { aimFound = true; aimV = p; }
            }
            if (p.x < 190 && p.y > 130 && !joyOn) {
                joyOn = true; float dx = (p.x - JOY.x) / JOY.r, dy = (p.y - JOY.y) / JOY.r; float l = std::sqrt(dx * dx + dy * dy);
                if (l > 1) { dx /= l; dy /= l; }
                joyV = Vector2{dx, dy};
                in.ax = std::fabs(dx) < 0.18f ? 0 : dx; in.ay = std::fabs(dy) < 0.18f ? 0 : dy;
            }
        }
        if (aimFound) {
            if (!wasAim) {      // بداية اللمس: اختر المجس الأقرب لإصبعك (أو كل المجسات الحرة)
                selIdx = -2; float bd = 28.f;
                for (int i = 0; i < W.nT; i++) {
                    Vector2 tp{W.t[i].p[Tentacle::N].x - wox, W.t[i].p[Tentacle::N].y - woy};
                    float d = std::hypot(tp.x - aimV.x, tp.y - aimV.y);
                    if (d < bd) { bd = d; selIdx = i; }
                }
            }
            in.aimOn = true; in.aimIdx = selIdx; in.aimX = aimV.x + wox; in.aimY = aimV.y + woy;
        }
        wasAim = aimFound;
        bool kJump = IsKeyDown(KEY_SPACE), kGrab = IsKeyDown(KEY_J), kEat = IsKeyDown(KEY_K);
        bool kAtk = IsKeyDown(KEY_L);
        bool k1 = IsKeyDown(KEY_ONE), k2 = IsKeyDown(KEY_TWO), k3 = IsKeyDown(KEY_THREE);
        float kx = (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D) ? 1.f : 0.f) - (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A) ? 1.f : 0.f);
        float ky = (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S) ? 1.f : 0.f) - (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W) ? 1.f : 0.f);
        if (kx != 0 || ky != 0) { in.ax = kx; in.ay = ky; }
        now.morph |= IsKeyDown(KEY_T); now.atk |= kAtk; now.jump |= kJump; now.grab |= kGrab; now.eat |= kEat;
        now.ab[0] |= k1; now.ab[1] |= k2; now.ab[2] |= k3;
        bm::applyButtons(in, now, prevBtn);
        bool down[8] = {now.jump, now.grab, now.eat, now.ab[0], now.ab[1], now.ab[2], now.atk, now.morph};
        bool anyPress = in.atk || in.jump || in.grab || in.eat || in.ab1 || in.ab2 || in.ab3;
        paused = bm::pauseToggle(paused, gear && !prevGear, IsKeyPressed(KEY_P));
        prevGear = gear;

        // ----- تحديث -----
        if (W.state != 0) {
            deadT += dt;
            if (deadT > 0.8f && (anyPress || IsKeyPressed(KEY_ENTER) || (!tps.empty() && !gear))) { W.init(); snapCam(); deadT = 0; }
        } else deadT = 0;
        if (!paused) {
            int steps = std::max(1, (int)std::ceil(dt / 0.0167f)); steps = std::min(steps, 4);
            for (int s = 0; s < steps; s++) {
                W.update(dt / steps, in);
                in.jump = in.grab = in.eat = in.ab1 = in.ab2 = in.ab3 = in.atk = in.morph = false;
            }
        }
        playEvents();
        if (W.saveDirtyNow()) writeSave(W.save);
        float tx = clampf(W.pos.x + W.facing * 40.f - VW * 0.5f, 0, MAPW * TILE - VW);        if (!demoLock) camX += (tx - camX) * clampf(6.f * dt, 0, 1);
        float ty = clampf(W.pos.y - VH * 0.55f + clampf(W.vel.y * 0.12f, -20.f, 30.f), 0, MAPH * TILE - VH);
        if (!demoLock) camY += (ty - camY) * clampf(5.f * dt, 0, 1);
        float shx = 0, shy = 0;
        if (W.shake > 0.1f) { shx = std::floor((float)GetRandomValue(-100, 100) / 100.f * W.shake * 0.5f); shy = std::floor((float)GetRandomValue(-100, 100) / 100.f * W.shake * 0.5f); }
        float ox = std::floor(camX) + shx, oy = std::floor(camY) + shy;

        // ----- رسم -----
        BeginTextureMode(rt);
        ClearBackground(C(10, 4, 7));
        drawBackground((float)W.time);
        drawTiles(ox, oy, W.time);
        drawExit(ox, oy, W.time);
        for (auto& b : W.bodies) {
            if (!b.alive) continue;
            // تحذيرات هجمات الزعماء تظهر قبل/أثناء الحركة الخطرة ولا تستبدل منطق التصادم.
            if (b.kind == MUTANT && b.st != B_DEAD && b.phase == 1) {
                Vector2 c = P(b.pos, ox, oy);
                float pulse = 0.5f + 0.5f * std::sin((float)W.time * 30.f);
                Color warn = C(255, 55, 65, (unsigned char)(110.f + pulse * 120.f));
                float dir = b.face >= 0 ? 1.f : -1.f;
                Vector2 start{c.x + dir * (b.r + 5.f), c.y + b.r + 2.f};
                Vector2 end{start.x + dir * 112.f, start.y};
                DrawLineEx(Vector2{start.x, start.y + 3.f}, Vector2{end.x, end.y + 3.f}, 7.f,
                           C(255, 20, 42, (unsigned char)(30.f + pulse * 45.f)));
                for (int mark = 0; mark < 4; ++mark) {
                    float x = start.x + dir * (18.f + mark * 25.f);
                    DrawLineEx(Vector2{x, start.y - 4.f}, Vector2{x + dir * 9.f, start.y}, 2.2f, warn);
                    DrawLineEx(Vector2{x + dir * 9.f, start.y}, Vector2{x, start.y + 4.f}, 2.2f, warn);
                }
            }
            if (b.kind == CONTAIN && b.st != B_DEAD && b.phase == 1) {
                Vector2 target = P(W.pos, ox, oy);
                float pulse = 0.5f + 0.5f * std::sin((float)W.time * 24.f);
                float radius = 13.f + pulse * 5.f;
                Color warn = C(255, 42, 75, (unsigned char)(130.f + pulse * 110.f));
                DrawCircleLines((int)target.x, (int)target.y + 5, radius, warn);
                DrawCircleLines((int)target.x, (int)target.y + 5, radius + 5.f, C(255, 35, 65, 75));
                DrawLineEx(Vector2{target.x - 4.f, target.y + 5.f}, Vector2{target.x + 4.f, target.y + 5.f}, 1.5f, warn);
                DrawLineEx(Vector2{target.x, target.y + 1.f}, Vector2{target.x, target.y + 9.f}, 1.5f, warn);
            }
            if (b.kind == BARREL) drawBarrel(b, ox, oy);
            else drawEnemy(b, ox, oy, (float)W.time);
            // تحذير مرئي لموجة ELITE الأرضية؛ نطاق الرسم يطابق نطاق الضرر في AI.
            if (b.kind == ELITE && b.st != B_DEAD && b.phase == 1) {
                Vector2 left = P(V2(b.pos.x - 126.f, b.pos.y + b.r + 3.f), ox, oy);
                Vector2 right = P(V2(b.pos.x + 126.f, b.pos.y + b.r + 3.f), ox, oy);
                float pulse = 0.5f + 0.5f * std::sin((float)W.time * 28.f);
                unsigned char alpha = (unsigned char)(105.f + pulse * 120.f);
                Color warn = C(255, 38, 62, alpha);
                Color glow = C(255, 24, 48, (unsigned char)(35.f + pulse * 45.f));
                DrawLineEx(Vector2{left.x, left.y + 3.f}, Vector2{right.x, right.y + 3.f}, 8.f, glow);
                for (int seg = 0; seg < 12; ++seg) {
                    float x0 = left.x + (right.x - left.x) * (seg / 12.f);
                    float x1 = left.x + (right.x - left.x) * ((seg + 0.72f) / 12.f);
                    DrawLineEx(Vector2{x0, left.y}, Vector2{x1, right.y}, 2.5f, warn);
                }
                DrawCircleV(left, 4.f + pulse * 2.f, warn);
                DrawCircleV(right, 4.f + pulse * 2.f, warn);
                const char* warning = "JUMP!";
                int tw = MeasureText(warning, 12);
                DrawText(warning, (int)((left.x + right.x) * 0.5f) - tw / 2,
                         (int)left.y - 23, 12, C(255, 150, 165, alpha));
            }
            // بقايا الزعيم تبقى واضحة وقابلة للتمييز حتى يمتصها اللاعب.
            if (b.st == B_DEAD && info(b.kind).boss) {
                Vector2 c = P(b.pos, ox, oy);
                float pulse = 0.5f + 0.5f * std::sin((float)W.time * 4.2f + b.pos.x * 0.01f);
                float aura = 13.f + pulse * 4.f;
                DrawCircleV(c, aura, C(170, 12, 48, 38));
                DrawCircleLines((int)c.x, (int)c.y, aura, C(245, 48, 88, 150));
                for (int k = 0; k < 6; ++k) {
                    float a = (float)k * 1.04719755f + (float)W.time * (0.35f + 0.08f * k);
                    Vector2 tip{c.x + std::cos(a) * (aura + 5.f + pulse * 3.f),
                                c.y + std::sin(a) * (aura + 5.f + pulse * 3.f)};
                    DrawLineEx(c, tip, 1.4f, C(220, 28, 72, 145));
                }
                if (len(b.pos - W.pos) <= W.reach + 24.f) {
                    DrawText("EAT", (int)c.x - 10, (int)c.y - 30, 10, C(255, 115, 145, 235));
                }
            }
        }
        drawLimbs(ox, oy);
        drawPlayer(ox, oy, (float)W.time);
        drawSlash(ox, oy);
        if (W.morph == 0) drawAimUI(ox, oy, (float)W.time);
        drawParticles(ox, oy);
        drawLights(ox, oy, (float)W.time);
        // تعتيم الأطراف + خطوط مسح خفيفة
        DrawRectangleGradientV(0, 0, VW, 50, C(0, 0, 0, 120), C(0, 0, 0, 0));
        DrawRectangleGradientV(0, VH - 60, VW, 60, C(0, 0, 0, 0), C(0, 0, 0, 130));
        for (int y = 0; y < VH; y += 2) DrawRectangle(0, y, VW, 1, C(0, 0, 0, 28));
        drawBossBar();
        drawHUD(joyOn, joyV, down, (float)W.time);
        if (paused) { DrawRectangle(0, 0, VW, VH, C(0, 0, 0, 140)); DrawText("PAUSED", VW / 2 - 36, 120, 20, C(255, 220, 220)); }
        EndTextureMode();

        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(rt.texture, Rectangle{0, 0, (float)VW, -(float)VH}, Rectangle{offx, offy, VW * sc, VH * sc}, Vector2{0, 0}, 0, WHITE);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
