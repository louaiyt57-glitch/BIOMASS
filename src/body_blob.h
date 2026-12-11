// Procedural body of the BIOMASS protagonist: one irregular crimson mass with
// short cosmetic fringe tendrils. Pure math (no raylib) so it can be unit
// tested and rendered offline. Physics stays authoritative: the mass is drawn
// around the physics position and never extends below the ground contact line.
#pragma once
#include <cmath>
#include <cstdint>

namespace bm {

struct BlobCircle {
    float x, y, r;
    uint8_t layer;   // 0 outline, 1 shade, 2 fill, 3 highlight, 4 dark pit
};

struct BlobInput {
    float cx, cy;        // physics centre
    float R;             // physics radius
    float t;             // time (s)
    float facing;        // +1 / -1
    float vx, vy;        // velocity
    float squash;        // landing squash 0..1
    float stepPhase;     // walk phase
};

namespace blob_detail {
inline float hash(int i, int k) {
    uint32_t h = (uint32_t)i * 374761393u + (uint32_t)k * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFF) / 65535.f;
}
}  // namespace blob_detail

static constexpr int BLOB_MAX = 1400;

// Dense cosmetic path along a physics tendril chain: linear sub-samples plus a
// small travelling wiggle that fades to zero at the tip, so a gripped tip stays
// exactly on its anchor. Returns the sample count (3*N+1). frac runs 0 root..1 tip.
inline int tendrilPath(const float* px, const float* py, int N, float t, int idx, float* ox, float* oy, float* frac) {
    int m = 0;
    for (int j = 0; j < N; j++) for (int s = 0; s < 3; s++) {
        float u = s / 3.f;
        float x = px[j] + (px[j + 1] - px[j]) * u, y = py[j] + (py[j + 1] - py[j]) * u;
        float f = (j + u) / N;
        float dx = px[j + 1] - px[j], dy = py[j + 1] - py[j];
        float l = std::sqrt(dx * dx + dy * dy) + 1e-4f;
        float amp = 2.2f * std::sin(f * 3.14159f) * (0.6f + 0.4f * blob_detail::hash(idx, 5));
        float w = std::sin(t * (2.4f + 0.5f * idx) - f * 9.f + idx * 1.7f) * amp;
        ox[m] = x - dy / l * w; oy[m] = y + dx / l * w; frac[m] = f; m++;
    }
    ox[m] = px[N]; oy[m] = py[N]; frac[m] = 1.f;
    return m + 1;
}


// Returns the number of circles written. Draw layer 0 for all circles first,
// then layers 1,2,3,4 in order, so the union gets one clean outline.
inline int buildBlob(const BlobInput& in, BlobCircle* out, int cap) {
    using blob_detail::hash;
    int n = 0;
    auto add = [&](float x, float y, float r, uint8_t l) {
        if (n < cap && r > 0.2f) out[n++] = BlobCircle{x, y, r, l};
    };
    const float R = in.R;
    const float floorY = in.cy + R + 1.f;                 // ground contact
    float run = std::fmin(std::fabs(in.vx) / 60.f, 1.f);
    float sx = 1.05f + in.squash * 0.25f + run * 0.10f;   // low and broad
    float sy = 0.72f - in.squash * 0.18f + std::fmin(std::fmax(-in.vy / 700.f, 0.f), 0.2f);
    const int L = 15;                                     // lobes
    struct Lobe { float x, y, r; } lobe[L + 1];
    // central mass
    float bodyY = in.cy + R * 0.28f;
    lobe[0] = {in.cx, bodyY, R * 0.80f};
    for (int i = 1; i <= L; i++) {
        float h1 = hash(i, 1), h2 = hash(i, 2), h3 = hash(i, 3);
        float a = (i - 1) * 6.2831853f / L + (h1 - 0.5f) * 0.7f;
        float breathe = 1.f + 0.10f * std::sin(in.t * (1.6f + h2 * 1.2f) + h3 * 6.28f)
                      + 0.06f * std::sin(in.stepPhase * 3.14159f * 2.f + h1 * 6.28f) * run;
        float d = R * (0.30f + 0.32f * h2) * breathe;
        float r = R * (0.30f + 0.22f * h3) * (0.5f + 0.5f * breathe);
        float lx = in.cx + std::cos(a) * d * sx;
        float ly = bodyY + std::sin(a) * d * sy;
        // lean with velocity: upper lobes lag behind
        float up = std::fmax(0.f, (bodyY - ly) / (R * 0.6f));
        lx -= in.vx * 0.020f * up;
        if (ly + r * sy > floorY) ly = floorY - r * sy;   // never below ground
        lobe[i] = {lx, ly, r};
    }
    for (int i = 0; i <= L; i++) {
        float ry = lobe[i].r * (i == 0 ? sy * 1.05f : 0.95f);
        (void)ry;
        add(lobe[i].x, lobe[i].y, lobe[i].r * (i == 0 ? sx * 0.80f : 1.f) + 1.6f, 0);
    }
    // cosmetic tendrils: many, long, thin, wavy; they sprawl over the floor and
    // rise around the core like the Carrion reference (not physics)
    const int F = 22;
    for (int k = 0; k < F; k++) {
        float h1 = hash(k + 40, 1), h2 = hash(k + 40, 2), h3 = hash(k + 40, 3);
        float side = (k & 1) ? 1.f : -1.f;
        float lift = h1;                                   // 0 = along the floor, 1 = rising
        float lenF = R * (2.2f + 3.8f * h2);
        float bx = in.cx + side * R * 0.35f * h3, by = bodyY - R * 0.15f * lift;
        const int S = 28;
        float x = bx, y = by;
        float ang = side > 0 ? -0.25f - 1.2f * lift : -2.9f + 1.2f * lift;   // initial heading
        float step = lenF / S;
        for (int s = 0; s <= S; s++) {
            float f = (float)s / S;
            ang += std::sin(in.t * (1.1f + h3) + f * (7.f + 6.f * h1) + h2 * 6.28f) * 0.22f
                 + (side > 0 ? 0.045f : -0.045f) * (lift > 0.5f ? 1.f : 0.f);   // risers curl over
            x += std::cos(ang) * step - in.vx * 0.004f; y += std::sin(ang) * step;
            if (y > floorY - 1.2f) { y = floorY - 1.2f; if (ang > 0) ang *= 0.4f; }
            float r = 1.2f * (1.f - f) + 0.55f;
            add(x, y, r + 1.0f, 0);
            add(x, y, r, (s % 6 == 5) ? 1 : 2);
        }
    }
    // shade, fill, highlight, pits
    for (int i = 0; i <= L; i++) {
        float rr = lobe[i].r * (i == 0 ? sx * 0.80f : 1.f);
        add(lobe[i].x, lobe[i].y, rr, 1);
    }
    for (int i = 0; i <= L; i++) {
        float rr = lobe[i].r * (i == 0 ? sx * 0.80f : 1.f);
        add(lobe[i].x - rr * 0.10f, lobe[i].y - rr * 0.14f, rr * 0.78f, 2);
    }
    for (int i = 0; i <= L; i++) {
        float rr = lobe[i].r * (i == 0 ? sx * 0.80f : 1.f);
        if (hash(i, 7) > 0.35f) add(lobe[i].x - rr * 0.30f, lobe[i].y - rr * 0.42f, 0.9f, 3);
    }
    for (int i = 0; i < 6; i++) {   // dark pits / veins texture
        float h1 = hash(i, 11), h2 = hash(i, 12);
        float a = h1 * 6.2831853f, d = h2 * R * 0.9f;
        add(in.cx + std::cos(a) * d * sx * 0.8f, bodyY + std::sin(a) * d * sy * 0.8f + 1.f, 0.9f + h2 * 0.8f, 4);
    }
    return n;
}

}  // namespace bm
