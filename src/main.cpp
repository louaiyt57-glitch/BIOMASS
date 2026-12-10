// BIOMASS - واجهة الرسم واللمس (raylib). الرسم بدقة 480x270 ثم تكبير بكسلي.
#include "raylib.h"
#include "game.h"
#include "ui.h"
#include "sprites.h"
#include "sprites_enemies.h"
#include "rig.h"
#include "tentacle_motion.h"
#include "sprite_pose_rig.h"
#include "character_motion.h"
#include "player_body_motion.h"
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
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
    const CharacterMotionProfile profile = characterMotionProfile(b.kind);
    const float baseFrequency = flee ? 18.f : (b.kind == MUTANT && b.phase == 2 ? 16.f : profile.gaitFrequency);
    float ph = t * baseFrequency + b.pos.x * 0.3f;
    float sw = std::sin(ph), spd = clampf(std::fabs(b.vel.x) / 40.f, 0.35f, 1.f);
    bob = std::sin(t * profile.idleFrequency + b.home.x) * profile.bodyBob;
    float mob = 1.f;  // الساق المفقودة لا تتأرجح
    if (dead) { ang[0] = 0.35f; ang[1] = 0.55f; ang[2] = -0.3f; ang[3] = 0.25f; ang[4] = -0.25f; bob = 0; return; }
    if (air) { for (int i = 0; i < 5; i++) ang[i] = 0.9f * std::sin(t * 14.f + i * 1.7f); return; }
    if (fly) {
        float fl = std::sin(t * profile.hoverFrequency + b.home.x);
        if (b.kind == CONTAIN) {
            // Containment boss: heavy hovering, guarded idle, then broad two-arm attack.
            bob = std::sin(t * profile.hoverFrequency + b.home.x) * profile.bodyBob;
            ang[0] = 0.04f * std::sin(t * 2.2f);
            ang[1] = 0.35f + profile.hoverAmplitude * fl;
            ang[2] = 0.35f - profile.hoverAmplitude * fl;
            if (b.phase == 1) { ang[1] = 1.65f; ang[2] = 1.65f; ang[0] = -0.18f; }
            else if (b.phase == 2) { ang[1] = -0.75f; ang[2] = -0.75f; ang[0] = 0.22f; }
        } else {
            { ang[1] = 0.55f + profile.hoverAmplitude * fl; ang[2] = 0.55f - profile.hoverAmplitude * fl; }
            bob = std::sin(t * profile.hoverFrequency * 0.32f + b.home.x) * profile.bodyBob;
        }
        return;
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
        ang[3] = sw * profile.legSwing * spd * mob; ang[4] = -sw * profile.legSwing * spd * mob;
        ang[1] = -sw * profile.armSwing * spd; ang[2] = sw * profile.armSwing * spd;
        ang[0] = 0.08f * std::sin(ph * 2.f);
        bob = -std::fabs(sw) * 1.3f * spd;
        if (b.kind == SPIDER) { ang[3] = std::sin(ph * 1.6f) * 0.45f; ang[4] = -std::sin(ph * 1.6f) * 0.45f; }
    } else {
        ang[1] = profile.idleSway * std::sin(t * profile.idleFrequency + b.home.x);
        ang[2] = -ang[1];
        ang[0] = profile.idleSway * 0.5f * std::sin(t * profile.idleFrequency * 0.75f);
    }
    if (flee) { ang[1] = 2.3f + 0.3f * std::sin(t * 22.f); ang[2] = 2.6f - 0.3f * std::sin(t * 22.f); }
    if (KK.melee > 0 && b.st != B_FLEE) {
        float dd = len(W.pos - b.pos);
        if (b.hitCd > 0.45f) { float k = (b.hitCd - 0.45f) / 0.25f; ang[1] = profile.hitRecoil * k + 0.3f; ang[2] = profile.hitRecoil * 0.78f * k + 0.3f; ang[0] = 0.35f; lean = 0.3f * k; }     // ضربة
        else if (b.hitCd <= 0 && dd < b.r + W.R + 22.f && W.state == 0) { ang[1] = ang[2] = -profile.attackWindup + 0.1f * std::sin(t * 25.f); ang[0] = -0.2f; lean = -0.12f; }   // تحضير
    }
    bool gun = b.kind == SOLDIER || b.kind == HEAVY;
    if (gun && (b.shootT < 0.5f || b.shots > 0 || b.kind == SOLDIER)) { ang[2] = 1.45f + 0.1f * std::sin(t * 3.f); ang[1] = 0.8f; }
    if (b.kind == MUTANT) {
        if (b.phase == 1) { ang[1] = ang[2] = 2.5f + 0.15f * std::sin(t * 30.f); ang[0] = -0.25f; }
        else if (b.phase == 2) { ang[2] = 1.3f; ang[1] = 1.0f; ang[0] = 0.3f; }
    }
    if (b.kind == ELITE) {
        // Elite boss: compact blade guard, cross-body strike, then recovery pose.
        if (b.shots > 0) { ang[0] = -0.08f; ang[1] = 0.35f; ang[2] = 1.45f; }
        if (b.hitCd > 0.45f) { ang[0] = 0.28f; ang[1] = 1.95f; ang[2] = 1.95f; ang[3] = -0.2f; ang[4] = -0.2f; }
    }
    if (b.kind == SPIDER && b.grounded <= 0) { ang[3] = 0.8f; ang[4] = -0.8f; }
    if (b.kind == EXPERIMENT && !moving) { ang[1] = 0.3f * std::sin(t * 5.f + b.pos.x); ang[2] = -ang[1]; }
    if (b.flash > 0.f) { float k = clampf(b.flash / 0.15f, 0.f, 1.f); ang[0] = -0.45f * k; ang[1] += profile.hitRecoil * k; ang[2] += profile.hitRecoil * 0.78f * k; lean = -0.22f * k; }   // ارتداد الضربة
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
    bm::constrainSpritePose(b.kind, ang);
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
        // Overlap adjacent cut-outs by two source pixels. The source art is one
        // connected sprite; zero-overlap crops expose transparent cracks as soon
        // as limbs rotate. Keep the authored pivot unchanged inside the expanded crop.
        const int sx0 = std::max(0, (int)r.x - 2), sy0 = std::max(0, (int)r.y - 2);
        const int sx1 = std::min((int)tw, (int)(r.x + r.w) + 2), sy1 = std::min((int)th, (int)(r.y + r.h) + 2);
        const float rw = (float)(sx1 - sx0), rh = (float)(sy1 - sy0);
        Rectangle src = {(float)sx0, (float)sy0, dirv > 0 ? rw : -rw, rh};
        float ox2 = pv[pi].x - sx0; if (dirv < 0) ox2 = rw - ox2;
        Rectangle dst = {std::floor(cc.x + w.x + 0.5f), std::floor(cc.y + w.y + 0.5f), std::floor(rw * SC + 0.5f), std::floor(rh * SC + 0.5f)};
        DrawTexturePro(tx, src, dst, Vector2{ox2 * SC, (pv[pi].y - sy0) * SC}, (a - ap * dirv) * 57.2958f, tint);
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

static TentacleRig gPlayerRigs[6];
static void drawPlayer(float ox, float oy, float t) {
    bool rage = W.rageT > 0;
    Color fill = rage ? C(255, 50, 120) : C(214, 16, 32), shade = rage ? C(150, 10, 70) : C(120, 6, 18), hi = C(255, 96, 104), line = C(22, 0, 6);
    // المجسات: حدود سوداء + أحمر + رأس منتفخ بحدقة سوداء مثل الرسم
    for (int i = 0; i < (W.morph == 0 ? W.nT : 0); i++) {      // الأشكال المتحوّلة بلا مجسات
        const Tentacle& tt = W.t[i];
        // Build a render skeleton from the live physics pose. Physics remains
        // authoritative for pinning/collisions; FABRIK supplies the bone chain
        // that drives the existing tapered pixel-art stroke renderer.
        TentacleRig& rig = gPlayerRigs[i];
        rig.seedPose(tt, i);
        const float movement = clampf((std::fabs(W.vel.x) +
                                       std::fabs(W.vel.y) * 0.25f) / 240.f, 0.f, 1.f);
        const float action = (W.atkT > 0.f || W.dashT > 0.f || W.hurt > 0.01f ||
                              W.rageT > 0.f) ? 1.f : movement;
        const float waveScale = tt.pinned ? 0.25f :
                                ((W.held >= 0 && W.heldArm == i) ? 0.12f : 1.f);
        rig.solve(tt.p[0], tt.p[Tentacle::N], t + float(i) * 0.31f,
                  action, 1.8f * waveScale);
        const float baseThickness = 2.5f + W.R * 0.34f;
        for (int j = 0; j < Tentacle::N; j++) {
            const float along = (float)j / (float)Tentacle::N;
            const float taper = 1.f - along;
            const float th = (baseThickness * taper) + 2.5f;
            const Vector2 a = P(rig.joints[j], ox, oy), b = P(rig.joints[j + 1], ox, oy);
            DrawLineEx(a, b, th + 2.f, line);
            DrawLineEx(a, b, th, (j % 2) ? shade : fill);
            // A short highlight travels independently along each tentacle.
            const float distance = std::fabs(along - sheenPosition);
            if (distance < 0.105f) {
                const float strength = (1.f - distance / 0.105f) * (0.45f + 0.55f * chainPulse);
                const Color glint = C(255, 96, 104, (int)(150.f * strength));
                DrawLineEx(Vector2{a.x, a.y - 1.f}, Vector2{b.x, b.y - 1.f},
                           std::max(1.f, th * 0.32f), glint);
            }
        }
        Vector2 tip = P(rig.joints[Tentacle::N], ox, oy);
        float tr = 2.5f + W.R * 0.07f;
