/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SCHALL&RAUM) */
#include "Art.h"
#include <cmath>
#include <functional>
#include <map>
#include <thread>
#include "../common/SwtdPicture.h"

using juce::Colour;
using juce::Image;
using P2 = juce::Point<float>;

namespace {
constexpr float PI = 3.14159265f;

inline juce::uint32 hash2(int x, int y, juce::uint32 seed)
{
    juce::uint32 h = (juce::uint32)x * 374761393u + (juce::uint32)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float hf(juce::uint32 h) { return (float)(h & 0xffffff) / 16777216.0f; }
float vnoise(float x, float y, juce::uint32 seed)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
    float a = hf(hash2(xi, yi, seed)), b = hf(hash2(xi + 1, yi, seed)), c = hf(hash2(xi, yi + 1, seed)), d = hf(hash2(xi + 1, yi + 1, seed));
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
inline float smooth(float a, float b, float x) { float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline juce::uint8 c8(float v) { return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v)); }

struct Rng {
    juce::uint32 s;
    explicit Rng(juce::uint32 seed) : s(seed * 2654435761u + 0x9E3779B9u) { if (!s) s = 1; next(); next(); }
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }
    float bi() { return next() * 2.0f - 1.0f; }
};

struct V3 { float x, y, z; };
inline V3 norm3(V3 a) { float l = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); return { a.x / l, a.y / l, a.z / l }; }
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross3(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }

/* rows of an image, shared out over the cores */
void parallelRows(int H, const std::function<void(int, int)> &band)
{
    int n = juce::jlimit(1, 16, (int)std::thread::hardware_concurrency());
    std::vector<std::thread> pool;
    for (int t = 1; t < n; t++) pool.emplace_back(band, H * t / n, H * (t + 1) / n);
    band(0, H / n);
    for (auto &th : pool) th.join();
}

/* a fingerprint's oil at a point: 0 .. 1, its ridges in it */
float oilAt(const std::vector<sr_art::Print> &prints, float fx, float fy)
{
    float oil = 0;
    for (auto &pr : prints) {
        float dx = fx - pr.at.x, dy = fy - pr.at.y;
        if (dx * dx + dy * dy > pr.size * pr.size * 2.2f) continue;
        float ca = std::cos(pr.angle), sa = std::sin(pr.angle);
        float u = (dx * ca + dy * sa) / pr.size, v = (-dx * sa + dy * ca) / (pr.size * 1.3f);
        float rr = u * u + v * v;
        if (rr > 1.2f) continue;
        float m = (1.0f - smooth(0.5f, 1.15f, rr)) * (0.55f + 0.45f * vnoise(fx * 0.4f, fy * 0.4f, pr.seed));
        float rad = std::sqrt(u * u + v * v * 0.8f) * pr.size;
        float ridge = 0.5f + 0.5f * std::sin(rad * 11.0f + 1.3f * vnoise(fx * 0.6f, fy * 0.6f, pr.seed + 1) + std::atan2(v, u) * 0.3f);
        oil = std::max(oil, m * (0.35f + 0.65f * ridge));
    }
    return oil;
}

void dust(juce::Graphics &g, float w, float h, juce::uint32 seed, float density, juce::Colour c)
{
    Rng r(seed);
    int n = (int)(w * h / density);
    for (int k = 0; k < n; k++) {
        float x = r.next() * w, y = r.next() * h, s = 0.2f + r.next() * r.next() * 0.95f;
        if (r.next() > 0.45f + 0.55f * y / h) continue;               /* (more toward the bottom) */
        g.setColour(c.withAlpha(0.10f + 0.35f * r.next()));
        g.fillEllipse(x, y, s, s * (0.7f + 0.5f * r.next()));
    }
    for (int k = 0; k < n / 45; k++) {                                /* lint */
        float x = r.next() * w, y = r.next() * h, a = r.next() * 2 * PI, len = 3.0f + r.next() * 9.0f;
        juce::Path p;
        p.startNewSubPath(x, y);
        p.quadraticTo(x + std::cos(a) * len * 0.5f + r.bi() * 2, y + std::sin(a) * len * 0.5f + r.bi() * 2,
                      x + std::cos(a + r.bi() * 0.6f) * len, y + std::sin(a + r.bi() * 0.6f) * len);
        g.setColour(c.withAlpha(0.12f + 0.14f * r.next()));
        g.strokePath(p, juce::PathStrokeType(0.18f + 0.15f * r.next()));
    }
}

std::map<juce::uint64, Image> *imgCache = nullptr;
std::map<juce::uint64, sr_art::KnobImages> *knobCache = nullptr;

void copyOut(Image &img, const std::vector<juce::PixelARGB> &px, int W, int H)
{
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            auto &q = px[(size_t)y * (size_t)W + (size_t)x];
            bd.setPixelColour(x, y, Colour(q.getRed(), q.getGreen(), q.getBlue(), q.getAlpha()));
        }
}

/* the lamp seen from a point: its direction, the half vector toward the eye, its strength there */
struct Lit { V3 l, eye, hv; float att; };
Lit litAt(float px, float py)
{
    const auto &L = sr_art::LAMP;
    V3 lw = { L.lx - px, L.ly - py, L.lz };
    float dist = std::sqrt(dot3(lw, lw));
    V3 l = { lw.x / dist, lw.y / dist, lw.z / dist }, eye = norm3({ L.vx - px, L.vy - py, L.vz });
    return { l, eye, norm3({ l.x + eye.x, l.y + eye.y, l.z + eye.z }), (L.lz * L.lz) / (dist * dist) * 0.65f + 0.35f };
}
} // namespace

namespace sr_art {

/* the lamp over the top left, in front of the panel; the eye in front of its middle */
const Light LAMP = { 420.0f, 60.0f, 1100.0f, 900.0f, 520.0f, 2600.0f };

void releaseCaches()
{
    delete imgCache; imgCache = nullptr;
    delete knobCache; knobCache = nullptr;
}

/* ---------------------------------------------------------------------------- ground metal --- */
Image groundMetal(int w, int h, float scale, Colour base, juce::uint32 seed, float ox, float oy,
                  const std::vector<juce::Rectangle<float>> &wear, const std::vector<Print> &prints)
{
    const int W = (int)std::lround((float)w * scale), H = (int)std::lround((float)h * scale);
    Image img = swtd::picture(Image::ARGB, W, H, false);
    const float br = base.getFloatRed() * 255, bg = base.getFloatGreen() * 255, bb = base.getFloatBlue() * 255;
    /* the grinding: lines along x, long and short, deep and shallow */
    auto streak = [seed](float fx, float fy) {
        return 0.45f * vnoise(fx * 0.0032f + 13.0f, fy * 1.6f, seed) + 0.3f * vnoise(fx * 0.011f, fy * 4.1f, seed + 1)
             + 0.25f * vnoise(fx * 0.045f, fy * 9.3f, seed + 2);
    };
    std::vector<juce::PixelARGB> px((size_t)W * (size_t)H);
    parallelRows(H, [&](int y0, int y1) {
        for (int y = y0; y < y1; y++)
            for (int x = 0; x < W; x++) {
                float fx = ((float)x + 0.5f) / scale, fy = ((float)y + 0.5f) / scale;
                float s0 = streak(fx, fy), e = 0.25f;
                float sy = (streak(fx, fy + e) - s0) / e;
                /* polished where hands go: the grinding worn flatter, a little brighter */
                float pol = 0;
                for (auto &r : wear) {
                    if (fx < r.getX() - 30 || fx > r.getRight() + 30 || fy < r.getY() - 30 || fy > r.getBottom() + 30) continue;
                    float dx = std::max({ r.getX() - fx, 0.0f, fx - r.getRight() }), dy = std::max({ r.getY() - fy, 0.0f, fy - r.getBottom() });
                    pol = std::max(pol, 1.0f - smooth(0.0f, 30.0f, std::sqrt(dx * dx + dy * dy)));
                }
                if (pol > 0) pol *= 0.4f + 0.6f * vnoise(fx * 0.06f, fy * 0.06f, seed + 5);
                float oil = prints.empty() ? 0.0f : oilAt(prints, fx, fy);
                V3 n = norm3({ 0.0f, -sy * 0.05f * (1.0f - 0.6f * pol), 1.0f });
                Lit L = litAt(fx + ox, fy + oy);
                float nl = std::max(0.0f, dot3(n, L.l)), nv = std::max(0.05f, dot3(n, L.eye));
                /* Ward's anisotropic reflection: sharp along the grinding, drawn out across it */
                V3 T = norm3({ 1.0f, 0.0f, -n.x }), B = cross3(n, T);
                float hn = std::max(0.05f, dot3(L.hv, n)), ht = dot3(L.hv, T), hb = dot3(L.hv, B);
                float aT = 0.035f + 0.02f * s0, aB = (0.26f + 0.1f * (s0 - 0.5f)) * (1.0f - 0.35f * pol);
                float ward = std::exp(-((ht / aT) * (ht / aT) + (hb / aB) * (hb / aB)) / (hn * hn)) / (4.0f * PI * aT * aB * std::sqrt(std::max(1e-3f, nl * nv)));
                float spec = (0.045f + 0.03f * pol) * (1.0f - 0.55f * oil) * ward * nl * L.att;
                spec *= juce::jlimit(0.15f, 1.6f, 0.4f + 1.8f * (s0 - 0.35f) + 0.6f * (vnoise(fx * 0.02f, fy * 0.9f, seed + 9) - 0.5f));   /* (broken up by the grinding) */
                spec += oil * 0.35f * std::pow(hn, 140.0f) * L.att;          /* (oil: a little mirror of its own) */
                spec = 0.6f * spec / (1.0f + 0.9f * spec);                       /* (bright, never burnt out) */
                float slow = (vnoise(fx * 0.004f, fy * 0.004f, seed + 3) - 0.5f) * 0.06f;
                float k = (0.93f + 0.16f * (s0 - 0.5f) + slow) * (0.62f + 0.36f * nl * L.att) * (1.0f - 0.05f * oil) * (1.0f + 0.05f * pol);
                float s255 = spec * 255.0f;
                px[(size_t)y * (size_t)W + (size_t)x] = juce::PixelARGB(255, c8(br * k + s255), c8(bg * k + s255 * 0.98f), c8(bb * k + s255 * 0.93f));
            }
    });
    copyOut(img, px, W, H);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(scale));
    dust(g, (float)w, (float)h, seed * 31u + 7u, 900.0f, Colour(0xffefece4));
    return img;
}

/* ----------------------------------------------------------------------------- powder coat --- */
Image powderCoat(int w, int h, float scale, Colour base, juce::uint32 seed, float ox, float oy, const std::vector<Print> &prints, float sheen)
{
    const int W = (int)std::lround((float)w * scale), H = (int)std::lround((float)h * scale);
    Image img = swtd::picture(Image::ARGB, W, H, false);
    const float br = base.getFloatRed() * 255, bg = base.getFloatGreen() * 255, bb = base.getFloatBlue() * 255;
    auto peel = [seed](float fx, float fy) {
        return 0.55f * vnoise(fx * 1.3f, fy * 1.3f, seed) + 0.3f * vnoise(fx * 3.1f, fy * 3.1f, seed + 11) + 0.15f * vnoise(fx * 7.3f, fy * 7.3f, seed + 17);
    };
    std::vector<juce::PixelARGB> px((size_t)W * (size_t)H);
    parallelRows(H, [&](int y0, int y1) {
        const float e = 0.5f / scale;
        for (int y = y0; y < y1; y++)
            for (int x = 0; x < W; x++) {
                float fx = ((float)x + 0.5f) / scale, fy = ((float)y + 0.5f) / scale;
                float h0 = peel(fx, fy), hx = (peel(fx + e, fy) - h0) / e, hy = (peel(fx, fy + e) - h0) / e;
                V3 n = norm3({ -hx * 0.055f, -hy * 0.055f, 1.0f });
                float gu = fx * 0.8f + fy * 0.6f, gv = -fx * 0.6f + fy * 0.8f;
                float gloss = 0.5f * vnoise(gu * 0.012f, gv * 0.017f, seed + 21) + 0.5f * vnoise(gu * 0.031f + 7.3f, gv * 0.029f, seed + 22);
                gloss = 0.3f + 0.6f * smooth(0.3f, 0.8f, gloss);
                float oil = prints.empty() ? 0.0f : oilAt(prints, fx, fy);
                Lit L = litAt(fx + ox, fy + oy);
                float diff = std::max(0.0f, dot3(n, L.l)), nh = std::max(0.0f, dot3(n, L.hv));
                float spec = ((0.03f + 0.12f * gloss * gloss) * sheen + 0.45f * oil) * std::pow(nh, 18.0f + 90.0f * gloss + 280.0f * oil) * L.att + 0.04f * sheen * std::pow(nh, 7.0f) * L.att;
                float k = (0.62f + 0.5f * diff * L.att) + (h0 - 0.5f) * 0.05f;
                float s255 = spec * 255.0f;
                px[(size_t)y * (size_t)W + (size_t)x] = juce::PixelARGB(255, c8(br * k + s255), c8(bg * k + s255 * 0.97f), c8(bb * k + s255 * 0.9f));
            }
    });
    copyOut(img, px, W, H);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(scale));
    dust(g, (float)w, (float)h, seed * 13u + 5u, 1500.0f, Colour(0xffbdbab2));
    return img;
}

/* -------------------------------------------------------------------------------------- oak --- */
Image woodCheek(int w, int h, float scale, bool right, float ox)
{
    const int W = (int)std::lround((float)w * scale), H = (int)std::lround((float)h * scale);
    Image img = swtd::picture(Image::ARGB, W, H, true);
    const juce::uint32 seed = right ? 0x0A11u : 0x0A12u;
    std::vector<juce::PixelARGB> px((size_t)W * (size_t)H);
    parallelRows(H, [&](int y0, int y1) {
        for (int y = y0; y < y1; y++)
            for (int x = 0; x < W; x++) {
                float fx = ((float)x + 0.5f) / scale, fy = ((float)y + 0.5f) / scale;
                float t = right ? 1.0f - fx / (float)w : fx / (float)w;          /* 0 the outside, 1 against the panel */
                const float rr = 16.0f;                                         /* the rounded corners */
                float cx = juce::jlimit(rr, (float)w - rr, fx), cy = juce::jlimit(rr, (float)h - rr, fy);
                float dc = std::hypot(fx - cx, fy - cy);
                if (dc > rr) { px[(size_t)y * (size_t)W + (size_t)x] = juce::PixelARGB(0, 0, 0, 0); continue; }
                float alpha = juce::jlimit(0.0f, 1.0f, (rr - dc) * scale + 0.5f);
                /* the grain: straight fine lines down the board, drifting a little, wider bands, the pores */
                float drift = 3.5f * vnoise(fx * 0.012f, fy * 0.004f, seed) + 1.2f * std::sin(fy * 0.009f + fx * 0.05f);
                float u = fx + drift;
                float gr = 0.55f * vnoise(u * 0.45f, fy * 0.0022f, seed + 3) + 0.3f * vnoise(u * 1.4f, fy * 0.007f, seed + 4)
                         + 0.15f * vnoise(u * 4.5f, fy * 0.03f, seed + 5);
                float lines = smooth(0.52f, 0.78f, gr) * 0.8f + 0.2f * smooth(0.6f, 0.9f, vnoise(u * 2.6f, fy * 0.012f, seed + 6));
                float bands = vnoise(u * 0.12f, fy * 0.004f, seed + 1);
                float pore = smooth(0.78f, 0.95f, vnoise(u * 3.0f, fy * 0.35f, seed + 2)) * smooth(0.4f, 0.7f, bands);
                float dark = 0.34f * lines + 0.2f * bands + 0.32f * pore;
                /* the profile: rounded at both edges (its normal across x) */
                const float edge = 0.14f;
                float sl = t < edge ? -(1.0f - t / edge) * 1.6f : t > 1.0f - edge ? (t - (1.0f - edge)) / edge * 1.6f : 0.0f;
                if (right) sl = -sl;
                V3 n = norm3({ -sl, 0.0f, 1.0f });
                Lit L = litAt(fx + ox, fy);
                float diff = std::max(0.0f, dot3(n, L.l)), nh = std::max(0.0f, dot3(n, L.hv));
                /* the varnish: worn in patches, so the lamp shows in it only here and there */
                float varnish = smooth(0.35f, 0.75f, vnoise(fx * 0.05f, fy * 0.012f, seed + 7)) * (1.0f - 0.6f * pore);
                float spec = (0.05f + 0.45f * varnish) * std::pow(nh, 25.0f + 140.0f * varnish) * L.att;
                float k = (0.42f + 0.66f * diff * L.att) * (t > 0.96f ? 0.55f : 1.0f);
                float r = (204.0f - 118.0f * dark) * k + spec * 255.0f;
                float g = (132.0f - 86.0f * dark) * k + spec * 240.0f;
                float b = (62.0f - 42.0f * dark) * k + spec * 205.0f;
                px[(size_t)y * (size_t)W + (size_t)x] = juce::PixelARGB(c8(alpha * 255.0f), c8(r), c8(g), c8(b));
            }
    });
    copyOut(img, px, W, H);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(scale));
    Rng r(seed);
    for (int i = 0; i < 6; i++) {                                     /* dents and scuffs from being carried around */
        float x = (float)w * (0.2f + 0.6f * r.next()), y = (float)h * r.next(), s = 0.8f + r.next() * 2.0f;
        g.setColour(Colour(0x38180c04)); g.fillEllipse(x - s, y - s * 0.6f, 2 * s, 1.2f * s);
        g.setColour(Colour(0x18ffffff)); g.fillEllipse(x - s * 0.6f, y - s * 0.9f, s, s * 0.5f);
    }
    for (int i = 0; i < 4; i++) {
        float x = (float)w * (0.15f + 0.7f * r.next()), y = (float)h * r.next(), len = 6.0f + r.next() * 22.0f;
        g.setColour(Colour(0x22ffe8c8)); g.drawLine(x, y, x + r.bi() * 4.0f, y + len, 0.4f);
    }
    juce::ColourGradient top(Colour(0x55000000), 0, 0, Colour(0x00000000), 0, 14, false);
    g.setGradientFill(top); g.fillRect(0, 0, w, 14);
    juce::ColourGradient bot(Colour(0x00000000), 0, (float)h - 20, Colour(0x80000000), 0, (float)h, false);
    g.setGradientFill(bot); g.fillRect(0.0f, (float)h - 20, (float)w, 20.0f);
    return img;
}

void scratches(juce::Graphics &g, juce::Rectangle<float> a, juce::uint32 seed, Colour light, Colour dark)
{
    Rng r(seed);
    for (int i = 0, n = 30 + (int)(r.next() * 14.0f); i < n; i++) {
        float x = a.getX() + r.next() * a.getWidth(), y = a.getY() + r.next() * a.getHeight();
        float len = 4.0f + r.next() * r.next() * 46.0f, an = r.bi() * 0.9f + (r.next() < 0.6f ? 0.0f : 1.57f);
        float x2 = x + std::cos(an) * len, y2 = y + std::sin(an) * len;
        g.setColour(light.withMultipliedAlpha(0.35f + 0.65f * r.next()));
        g.drawLine(x, y, x2, y2, 0.3f);
        g.setColour(dark.withMultipliedAlpha(0.5f));
        g.drawLine(x, y + 0.35f, x2, y2 + 0.35f, 0.25f);
    }
}

/* ------------------------------------------------------------------------------------ knobs --- */
KnobImages knob(float d, P2 at, juce::uint32 variant, float scale)
{
    if (knobCache == nullptr) knobCache = new std::map<juce::uint64, KnobImages>();
    juce::uint64 key = ((juce::uint64)(int)(scale * 4) << 56) ^ ((juce::uint64)(int)(d * 10) << 40) ^ ((juce::uint64)(int)at.x << 20) ^ (juce::uint64)(int)at.y ^ ((juce::uint64)variant << 8);
    if (auto it = knobCache->find(key); it != knobCache->end()) return it->second;
    Rng rv(variant);
    /* each its own: the black a hair warmer or greyer (one replaced once), its gloss, how worn its top is, the ribs */
    const bool replaced = rv.next() < 0.08f;
    const float tint = rv.bi() * 0.006f + (replaced ? 0.012f : 0.0f), polish = rv.next(), scuffs = rv.next();
    const int N = (int)std::lround(d * (replaced ? 0.75f : 0.95f));
    const float size = d + 34.0f, R = d * 0.5f, C = size * 0.5f;
    const int S = (int)std::ceil(size * scale);
    KnobImages out;
    out.size = size;
    out.body = swtd::picture(Image::ARGB, S, S, true);
    out.gloss = swtd::picture(Image::ARGB, S, S, true);
    Lit L = litAt(at.x, at.y);
    /* the shadow on the panel: soft, away from the lamp */
    {
        juce::Graphics g(out.body);
        g.addTransform(juce::AffineTransform::scale(scale));
        float sx = -L.l.x / L.l.z * 7.0f, sy = -L.l.y / L.l.z * 7.0f;
        for (int i = 0; i < 12; i++) {
            float t = (float)i / 11.0f, rr = R + 1.0f + t * 10.0f;
            g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.075f * (1.0f - t)));
            g.fillEllipse(C - rr + sx * (0.5f + t), C - rr + sy * (0.5f + t), rr * 2, rr * 2);
        }
        g.setColour(Colour(0x90000000)); g.fillEllipse(C - R - 0.5f + sx * 0.2f, C - R + sy * 0.2f + 0.6f, 2 * R + 1, 2 * R + 1);
    }
    const juce::uint32 ns = variant * 7u + 3u;
    auto height = [&](float x, float y) {
        float r = std::sqrt(x * x + y * y), rho = r / R;
        if (rho < 0.70f) return 10.0f + 1.5f * (1.0f - (rho / 0.7f) * (rho / 0.7f)) + 0.012f * std::sin(r * 7.0f) + 0.02f * vnoise(x * 2.0f, y * 2.0f, ns);
        if (rho < 0.77f) { float t = (rho - 0.70f) / 0.07f; return 10.0f - t * t * 1.4f; }
        if (rho < 0.93f) {
            float t = (rho - 0.77f) / 0.16f, th = std::atan2(y, x);
            float rib = std::abs(std::sin((float)N * th * 0.5f));
            return 8.6f - t * 5.0f + 0.45f * std::pow(rib, 0.6f) * (1.0f - 0.3f * t);
        }
        if (rho <= 1.0f) { float t = (rho - 0.93f) / 0.07f; return 3.4f * std::cos(t * PI * 0.5f); }
        return 0.0f;
    };
    {
        Image::BitmapData bb(out.body, Image::BitmapData::readWrite), bg(out.gloss, Image::BitmapData::writeOnly);
        const int SS = 2;
        for (int yy = 0; yy < S; yy++)
            for (int xx = 0; xx < S; xx++) {
                float cr = 0, cg = 0, cb = 0, cov = 0, gl = 0;
                for (int sy = 0; sy < SS; sy++)
                    for (int sx = 0; sx < SS; sx++) {
                        float x = ((float)xx + ((float)sx + 0.5f) / SS) / scale - C, y = ((float)yy + ((float)sy + 0.5f) / SS) / scale - C;
                        float rho = std::sqrt(x * x + y * y) / R;
                        if (rho > 1.0f) continue;
                        const float e = 0.06f;
                        float h0 = height(x, y);
                        V3 n = norm3({ -(height(x + e, y) - h0) / e, -(height(x, y + e) - h0) / e, 1.0f });
                        bool top = rho < 0.72f;
                        float alb = (top ? 0.055f : 0.04f) + tint;
                        /* the top: satin, worn smoother where the fingers go; scuffs */
                        float sh = top ? 70.0f + 120.0f * polish : 28.0f, ks = top ? 0.30f + 0.25f * polish : 0.42f;
                        if (top) {
                            float sc = smooth(0.62f, 0.9f, vnoise(x * 0.9f + 3.0f, y * 0.3f, ns + 5)) * scuffs;
                            ks *= 1.0f - 0.5f * sc; alb += 0.03f * sc;
                        }
                        float diff = std::max(0.0f, dot3(n, L.l)), nh = std::max(0.0f, dot3(n, L.hv));
                        float fres = std::pow(1.0f - std::max(0.0f, dot3(n, L.eye)), 4.0f);
                        float spec = (ks * std::pow(nh, sh) + 0.018f * std::pow(nh, 8.0f) + 0.08f * fres) * L.att;
                        float lv = alb * (0.35f + 0.9f * diff * L.att) * 255.0f;
                        if (top) { gl += spec; cr += lv; cg += lv; cb += lv * 1.04f; }
                        else { cr += lv + spec * 255.0f; cg += lv + spec * 250.0f; cb += lv * 1.04f + spec * 238.0f; }
                        cov += 1.0f;
                    }
                if (cov <= 0) { bg.setPixelColour(xx, yy, Colour(0x00000000)); continue; }
                float a = cov / (float)(SS * SS);
                Colour k(c8(cr / cov), c8(cg / cov), c8(cb / cov));
                Colour under = bb.getPixelColour(xx, yy);
                bb.setPixelColour(xx, yy, under.interpolatedWith(k.withAlpha(1.0f), a).withAlpha(juce::jmax(under.getFloatAlpha(), a)));
                float gv = juce::jlimit(0.0f, 1.0f, gl / (float)(SS * SS));
                bg.setPixelColour(xx, yy, Colour::fromFloatRGBA(1.0f, 0.98f, 0.94f, gv));
            }
    }
    /* dust in the ribs and on the top */
    {
        juce::Graphics g(out.body);
        g.addTransform(juce::AffineTransform::scale(scale));
        for (int i = 0, n = 3 + (int)(rv.next() * 8.0f); i < n; i++) {
            float a = rv.next() * 2.0f * PI, rr = R * (0.78f + 0.2f * rv.next()), sz = 0.15f + rv.next() * 0.28f;
            g.setColour(Colour(0xffd6d1c6).withAlpha(0.3f + 0.4f * rv.next()));
            g.fillEllipse(C + std::sin(a) * rr - sz, C - std::cos(a) * rr - sz, 2 * sz, 2 * sz);
        }
        for (int i = 0, n = (int)(rv.next() * 3.0f); i < n; i++) {
            float a = rv.next() * 2.0f * PI, rr = R * 0.65f * rv.next(), sz = 0.14f + rv.next() * 0.2f;
            g.setColour(Colour(0xffc7c2b6).withAlpha(0.25f + 0.25f * rv.next()));
            g.fillEllipse(C + std::sin(a) * rr - sz, C - std::cos(a) * rr - sz, 2 * sz, 2 * sz);
        }
    }
    (*knobCache)[key] = out;
    return out;
}

Image buttonCap(float d, P2 at, juce::uint32 variant, float scale)
{
    if (imgCache == nullptr) imgCache = new std::map<juce::uint64, Image>();
    juce::uint64 key = (1ull << 62) ^ ((juce::uint64)(int)(scale * 4) << 56) ^ ((juce::uint64)(int)(d * 10) << 40) ^ ((juce::uint64)(int)at.x << 20) ^ (juce::uint64)(int)at.y;
    if (auto it = imgCache->find(key); it != imgCache->end()) return it->second;
    Rng rv(variant);
    const float size = d + 20.0f, R = d * 0.5f, C = size * 0.5f;
    const int S = (int)std::ceil(size * scale);
    Image img = swtd::picture(Image::ARGB, S, S, true);
    Lit L = litAt(at.x, at.y);
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(scale));
        /* the hole in the face: its dark collar, the shadow inside */
        g.setColour(Colour(0x55000000)); g.fillEllipse(C - R - 4.0f, C - R - 3.2f, 2 * R + 8.0f, 2 * R + 8.0f);
        g.setColour(Colour(0xff0d0d0e)); g.fillEllipse(C - R - 3.0f, C - R - 3.0f, 2 * R + 6.0f, 2 * R + 6.0f);
        g.setColour(Colour(0x40ffffff)); g.drawEllipse(C - R - 3.3f, C - R - 2.7f, 2 * R + 6.6f, 2 * R + 6.6f, 0.6f);
    }
    const float tint = rv.bi() * 0.008f, polish = rv.next();
    auto height = [&](float x, float y) {
        float rho = std::sqrt(x * x + y * y) / R;
        if (rho < 0.8f) return 4.0f + 0.9f * (1.0f - (rho / 0.8f) * (rho / 0.8f));   /* a low dome */
        float t = (rho - 0.8f) / 0.2f;
        return 4.0f - t * t * 3.0f;
    };
    Image::BitmapData bd(img, Image::BitmapData::readWrite);
    const int SS = 2;
    for (int yy = 0; yy < S; yy++)
        for (int xx = 0; xx < S; xx++) {
            float cr = 0, cov = 0, cs = 0;
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++) {
                    float x = ((float)xx + ((float)sx + 0.5f) / SS) / scale - C, y = ((float)yy + ((float)sy + 0.5f) / SS) / scale - C;
                    if (x * x + y * y > R * R) continue;
                    const float e = 0.05f;
                    float h0 = height(x, y);
                    V3 n = norm3({ -(height(x + e, y) - h0) / e, -(height(x, y + e) - h0) / e, 1.0f });
                    float diff = std::max(0.0f, dot3(n, L.l)), nh = std::max(0.0f, dot3(n, L.hv));
                    float fres = std::pow(1.0f - std::max(0.0f, dot3(n, L.eye)), 4.0f);
                    cr += (0.06f + tint) * (0.4f + 0.85f * diff * L.att);
                    cs += ((0.22f + 0.2f * polish) * std::pow(nh, 60.0f + 60.0f * polish) + 0.012f * std::pow(nh, 6.0f) + 0.06f * fres) * L.att;
                    cov += 1;
                }
            if (cov <= 0) continue;
            float a = cov / (float)(SS * SS);
            float v = cr / cov * 255.0f, s = cs / cov * 255.0f;
            Colour k(c8(v + s), c8(v + s * 0.98f), c8(v * 1.04f + s * 0.94f));
            Colour under = bd.getPixelColour(xx, yy);
            bd.setPixelColour(xx, yy, under.interpolatedWith(k, a).withAlpha(juce::jmax(under.getFloatAlpha(), a)));
        }
    (*imgCache)[key] = img;
    return img;
}

Image faderCap(P2 at, juce::uint32 variant, float scale)
{
    if (imgCache == nullptr) imgCache = new std::map<juce::uint64, Image>();
    juce::uint64 key = (2ull << 62) ^ ((juce::uint64)(int)(scale * 4) << 56) ^ ((juce::uint64)(int)at.x << 20) ^ (juce::uint64)(int)at.y;
    if (auto it = imgCache->find(key); it != imgCache->end()) return it->second;
    Rng rv(variant);
    const float W = 44, H = 34, CX = 22, CY = 15, A = 15.0f, Bh = 9.0f, RR = 2.5f;
    const int IW = (int)std::ceil(W * scale), IH = (int)std::ceil(H * scale);
    Image img = swtd::picture(Image::ARGB, IW, IH, true);
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(scale));
        for (int i = 0; i < 9; i++) {
            float t = (float)i / 8.0f;
            g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.09f * (1.0f - t)));
            g.fillRoundedRectangle(juce::Rectangle<float>(CX - A, CY - Bh + 4.0f, 2 * A, 2 * Bh + 3.0f).expanded(t * 5.0f), 3.0f + t * 4.0f);
        }
    }
    Lit L = litAt(at.x, at.y);
    const float wear = rv.next(), tint = rv.bi() * 0.012f;
    auto sdBox = [](float x, float y, float a, float b, float r) {
        float qx = std::abs(x) - a + r, qy = std::abs(y) - b + r;
        float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
        return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
    };
    auto height = [&](float x, float y) {
        float dd = sdBox(x, y, A, Bh, RR), dy = y / Bh;
        float z = 4.0f + 0.8f * dy * dy;
        float ady = std::abs(dy);
        if (ady > 0.4f && ady < 0.92f) { float r0 = std::sin((ady - 0.4f) / 0.52f * 3.0f * PI); z += 0.15f * r0 * r0; }
        if (-dd < 1.5f) { float t = 1.5f - std::max(0.0f, -dd); z -= t * t * 0.6f; }
        return z;
    };
    Image::BitmapData bd(img, Image::BitmapData::readWrite);
    const int SS = 2;
    for (int yy = 0; yy < IH; yy++)
        for (int xx = 0; xx < IW; xx++) {
            float r = 0, gg = 0, b = 0, cov = 0;
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++) {
                    float x = ((float)xx + ((float)sx + 0.5f) / SS) / scale - CX, y = ((float)yy + ((float)sy + 0.5f) / SS) / scale - CY;
                    float dTop = sdBox(x, y, A, Bh, RR);
                    if (dTop <= 0) {
                        const float e = 0.08f;
                        float h0 = height(x, y);
                        V3 n = norm3({ -(height(x + e, y) - h0) / e, -(height(x, y + e) - h0) / e, 1.0f });
                        float alb = 0.07f + tint;
                        bool line = std::abs(y) < 0.75f && std::abs(x) < A - 2.0f;
                        if (line) alb = 0.85f * (1.0f - 0.5f * wear * (1.0f - smooth(2.0f, 9.0f, std::abs(x))));
                        float diff = std::max(0.0f, dot3(n, L.l)), nh = std::max(0.0f, dot3(n, L.hv));
                        float bevel = 1.0f - smooth(0.0f, 1.5f, -dTop);
                        float spec = (0.25f * std::pow(nh, 30.0f) + 0.05f * std::pow(nh, 5.0f) + 0.5f * bevel * std::pow(nh, 14.0f)) * L.att;
                        if (line) spec *= 0.5f;
                        float lv = alb * (0.38f + 0.85f * diff * L.att);
                        r += lv + spec; gg += lv + spec * 0.97f; b += lv * 1.03f + spec * 0.92f;
                        cov += 1;
                    } else if (std::abs(x) < A && y > 0 && y < Bh + 4.0f && sdBox(x, y - 2.0f, A, Bh + 2.0f, 2.0f) <= 0) {
                        float t = (y - Bh) / 4.0f;                                   /* the front face, in its own shadow */
                        float lv = 0.05f * (0.25f + 0.3f * (1.0f - t));
                        r += lv; gg += lv; b += lv * 1.05f; cov += 1;
                    }
                }
            if (cov <= 0) continue;
            float a = cov / (float)(SS * SS);
            Colour k(c8(r / cov * 255.0f), c8(gg / cov * 255.0f), c8(b / cov * 255.0f));
            Colour under = bd.getPixelColour(xx, yy);
            bd.setPixelColour(xx, yy, under.interpolatedWith(k, a).withAlpha(juce::jmax(under.getFloatAlpha(), a)));
        }
    (*imgCache)[key] = img;
    return img;
}

/* ------------------------------------------------------------------------------- the small parts --- */
void led(juce::Graphics &g, P2 c, float r, float on, Colour col)
{
    on = juce::jlimit(0.0f, 1.0f, on);
    /* its holder: a black ring with a lit edge */
    g.setColour(Colour(0x70000000)); g.fillEllipse(c.x - r - 2.6f, c.y - r - 2.0f, 2 * r + 5.2f, 2 * r + 5.2f);
    juce::ColourGradient ring(Colour(0xff4a4b4f), c.x - r, c.y - r - 2, Colour(0xff0b0b0c), c.x + r, c.y + r + 2, false);
    g.setGradientFill(ring); g.fillEllipse(c.x - r - 2.0f, c.y - r - 2.0f, 2 * r + 4.0f, 2 * r + 4.0f);
    g.setColour(Colour(0xff050505)); g.fillEllipse(c.x - r - 0.6f, c.y - r - 0.6f, 2 * r + 1.2f, 2 * r + 1.2f);
    if (on > 0.01f)
        for (int i = 6; i >= 1; i--) {
            g.setColour(col.withAlpha(0.055f * on));
            float e = r + (float)i * 1.8f;
            g.fillEllipse(c.x - e, c.y - e, 2 * e, 2 * e);
        }
    /* the lens: a diffused red dome; lit, its core almost white */
    auto off = col.withMultipliedBrightness(0.3f).withMultipliedSaturation(0.75f);
    juce::ColourGradient lg(off.interpolatedWith(Colour(0xffffe8de), on * 0.85f), c.x - r * 0.2f, c.y - r * 0.25f,
                            off.darker(0.6f).interpolatedWith(col, on), c.x + r, c.y + r, true);
    g.setGradientFill(lg); g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour(Colour(0x70ffffff)); g.fillEllipse(c.x - r * 0.6f, c.y - r * 0.7f, r * 0.62f, r * 0.42f);
    g.setColour(Colour(0x30ffffff)); g.fillEllipse(c.x + r * 0.15f, c.y + r * 0.25f, r * 0.35f, r * 0.25f);
}

void jack(juce::Graphics &g, P2 c, float r, juce::uint32 v)
{
    Rng rv(v);
    /* the hex nut (nickel, a little dulled), its washer, the socket's sleeve and black throat */
    g.setColour(Colour(0x60000000)); g.fillEllipse(c.x - r * 1.2f, c.y - r * 1.05f, r * 2.5f, r * 2.5f);
    juce::ColourGradient wg(Colour(0xffd4d6d8), c.x - r, c.y - r, Colour(0xff55585c), c.x + r, c.y + r, false);
    g.setGradientFill(wg); g.fillEllipse(c.x - r * 1.12f, c.y - r * 1.12f, r * 2.24f, r * 2.24f);
    juce::Path hex;
    float rot = rv.next() * PI / 3.0f;
    for (int i = 0; i < 6; i++) {
        float a = rot + (float)i * PI / 3.0f;
        P2 p(c.x + std::cos(a) * r * 0.98f, c.y + std::sin(a) * r * 0.98f);
        if (i == 0) hex.startNewSubPath(p); else hex.lineTo(p);
    }
    hex.closeSubPath();
    juce::DropShadow(Colour(0x90000000), 3, { 1, 2 }).drawForPath(g, hex);
    juce::ColourGradient ng(Colour(0xffe6e8ea), c.x - r * 0.7f, c.y - r * 0.8f, Colour(0xff4c4f53), c.x + r * 0.8f, c.y + r * 0.9f, false);
    ng.addColour(0.5, Colour(0xff9a9da1));
    g.setGradientFill(ng); g.fillPath(hex);
    for (int i = 0; i < 6; i++) {                                    /* the facets: each its own light */
        float a0 = rot + (float)i * PI / 3.0f, a1 = a0 + PI / 3.0f, am = (a0 + a1) * 0.5f;
        float lit = 0.5f + 0.5f * std::cos(am + 2.3f);
        juce::Path f;
        f.startNewSubPath(c);
        f.lineTo(c.x + std::cos(a0) * r * 0.98f, c.y + std::sin(a0) * r * 0.98f);
        f.lineTo(c.x + std::cos(a1) * r * 0.98f, c.y + std::sin(a1) * r * 0.98f);
        f.closeSubPath();
        g.setColour((lit > 0.5f ? Colour(0xffffffff) : Colour(0xff000000)).withAlpha(0.18f * std::abs(lit - 0.5f) * 2.0f));
        g.fillPath(f);
    }
    g.setColour(Colour(0x70000000)); g.strokePath(hex, juce::PathStrokeType(0.6f));
    float ri = r * 0.6f;
    juce::ColourGradient sl(Colour(0xffb8babd), c.x - ri, c.y - ri, Colour(0xff3c3e41), c.x + ri, c.y + ri, false);
    g.setGradientFill(sl); g.fillEllipse(c.x - ri, c.y - ri, 2 * ri, 2 * ri);
    for (float rr = ri - 0.4f; rr > ri * 0.7f; rr -= 0.45f) { g.setColour(Colour(0x22000000)); g.drawEllipse(c.x - rr, c.y - rr, 2 * rr, 2 * rr, 0.25f); }
    float rt = r * 0.38f;
    juce::ColourGradient th(Colour(0xff000000), c.x + rt * 0.2f, c.y + rt * 0.3f, Colour(0xff26272a), c.x - rt, c.y - rt, true);
    g.setGradientFill(th); g.fillEllipse(c.x - rt, c.y - rt, 2 * rt, 2 * rt);
    g.setColour(Colour(0x55ffffff)); g.drawEllipse(c.x - rt, c.y - rt + 0.4f, 2 * rt, 2 * rt, 0.5f);
}

void screw(juce::Graphics &g, P2 c, float r, juce::uint32 seed, bool black)
{
    Rng rn(seed);
    g.setColour(Colour(0x90000000)); g.fillEllipse(c.x - r - 0.8f, c.y - r + 1.0f, r * 2 + 1.6f, r * 2 + 1.6f);
    juce::ColourGradient body(black ? Colour(0xff55575b) : Colour(0xffd3d5d7), c.x - r * 0.5f, c.y - r * 0.6f,
                              black ? Colour(0xff0b0b0c) : Colour(0xff4a4c50), c.x + r * 0.6f, c.y + r * 0.8f, true);
    g.setGradientFill(body); g.fillEllipse(c.x - r, c.y - r, r * 2, r * 2);
    g.setColour(Colour(0x60000000)); g.drawEllipse(c.x - r, c.y - r, r * 2, r * 2, 0.6f);
    juce::Path hex;                                                   /* a hex socket */
    float rot = rn.next() * PI;
    for (int i = 0; i < 6; i++) {
        float a = rot + (float)i * PI / 3.0f;
        P2 p(c.x + std::cos(a) * r * 0.45f, c.y + std::sin(a) * r * 0.45f);
        if (i == 0) hex.startNewSubPath(p); else hex.lineTo(p);
    }
    hex.closeSubPath();
    g.setColour(Colour(0xff050505)); g.fillPath(hex);
    g.setColour(Colour(0x40ffffff)); g.strokePath(hex, juce::PathStrokeType(0.35f), juce::AffineTransform::translation(0.3f, 0.4f));
    g.setColour(Colour(0x50ffffff)); g.fillEllipse(c.x - r * 0.6f, c.y - r * 0.75f, r * 0.5f, r * 0.3f);
    if (rn.next() > 0.4f) {                                           /* a scratch from the key */
        float a2 = rn.next() * 2 * PI;
        g.setColour(Colour(0x40ffffff));
        g.drawLine(c.x + std::cos(a2) * r * 0.5f, c.y + std::sin(a2) * r * 0.5f, c.x + std::cos(a2) * r * 0.92f, c.y + std::sin(a2) * r * 0.92f, 0.3f);
    }
}

void rearStrip(juce::Graphics &g, juce::Rectangle<float> r)
{
    juce::ColourGradient cg(Colour(0xff060607), 0, r.getY(), Colour(0xff222326), 0, r.getBottom() - 6, false);
    g.setGradientFill(cg); g.fillRect(r);
    g.setColour(Colour(0xff34353a)); g.drawLine(r.getX(), r.getBottom() - 6.5f, r.getRight(), r.getBottom() - 6.5f, 1.0f);
    juce::ColourGradient lip(Colour(0xff8c8f93), 0, r.getBottom() - 6, Colour(0xff3a3c40), 0, r.getBottom(), false);
    g.setGradientFill(lip); g.fillRect(r.withTop(r.getBottom() - 6));
}

static void knurl(juce::Graphics &g, juce::Rectangle<float> b, int n, float bright)
{
    for (int i = 0; i < n; i++) {
        float t = ((float)i + 0.5f) / (float)n;
        float l = std::pow(std::sin(t * PI), 0.7f);
        float v = 18.0f + 70.0f * l * bright * (0.7f + 0.3f * std::sin(t * 9.0f));
        g.setColour(Colour(c8(v), c8(v), c8(v + 2)));
        g.drawLine(b.getX() + b.getWidth() * t, b.getY(), b.getX() + b.getWidth() * t, b.getBottom(), b.getWidth() / (float)n * 0.55f);
    }
}
void rearJack(juce::Graphics &g, P2 c, float r, juce::uint32 v)
{
    Rng rn(v);
    juce::Rectangle<float> nut(c.x - r, c.y - r * 0.55f, 2 * r, r * 1.3f);
    g.setColour(Colour(0x90000000)); g.fillRoundedRectangle(nut.translated(0, 2.5f).expanded(1.5f), 3.0f);
    juce::ColourGradient body(Colour(0xff2a2b2e), nut.getX(), 0, Colour(0xff0c0c0d), nut.getRight(), 0, false);
    body.addColour(0.3, Colour(0xff3c3d41));
    g.setGradientFill(body); g.fillRoundedRectangle(nut, 2.5f);
    knurl(g, nut.reduced(2.0f, 3.0f), 18, 0.8f + 0.3f * rn.next());
    juce::Rectangle<float> top(c.x - r * 0.98f, nut.getY() - r * 0.24f, r * 1.96f, r * 0.5f);
    juce::ColourGradient tg(Colour(0xff5a5b60), top.getX(), top.getY(), Colour(0xff151517), top.getRight(), top.getBottom(), false);
    g.setGradientFill(tg); g.fillEllipse(top);
    g.setColour(Colour(0xff050505)); g.fillEllipse(top.reduced(r * 0.42f, r * 0.11f));
    g.setColour(Colour(0x50ffffff)); g.drawEllipse(top.reduced(0.6f), 0.7f);
}
void rearSwitch(juce::Graphics &g, P2 c)
{
    juce::Rectangle<float> b(c.x - 15, c.y - 13, 30, 26);
    g.setColour(Colour(0xa0000000)); g.fillRoundedRectangle(b.translated(0, 3).expanded(2), 4);
    g.setColour(Colour(0xff111112)); g.fillRoundedRectangle(b.expanded(2.5f), 4);
    juce::ColourGradient rg(Colour(0xffff4a3a), b.getX(), b.getY(), Colour(0xff8a0f0a), b.getX(), b.getBottom(), false);
    rg.addColour(0.45, Colour(0xffd8251a));
    g.setGradientFill(rg); g.fillRoundedRectangle(b, 3);
    g.setColour(Colour(0x60ffffff)); g.drawLine(b.getX() + 3, b.getY() + 2, b.getRight() - 3, b.getY() + 2, 1.2f);
    g.setColour(Colour(0x50000000)); g.drawLine(b.getX() + 2, b.getCentreY() + 2, b.getRight() - 2, b.getCentreY() + 2, 1.0f);
}
void rearMidi(juce::Graphics &g, P2 c, float r)
{
    /* a DIN socket's metal shell, seen over the edge */
    juce::Rectangle<float> b(c.x - r, c.y - r * 0.55f, 2 * r, r * 1.2f);
    g.setColour(Colour(0x80000000)); g.fillRoundedRectangle(b.translated(0, 2).expanded(1), r * 0.5f);
    juce::ColourGradient mg(Colour(0xff6c6e72), b.getX(), 0, Colour(0xff2a2b2e), b.getRight(), 0, false);
    mg.addColour(0.35, Colour(0xffb4b6ba));
    g.setGradientFill(mg); g.fillRoundedRectangle(b, r * 0.5f);
    g.setColour(Colour(0xff0b0b0c)); g.fillEllipse(b.reduced(r * 0.25f, r * 0.2f));
    for (int i = 0; i < 5; i++) {
        float a = PI * (0.15f + 0.175f * (float)i);
        g.setColour(Colour(0xff8a8c90));
        g.fillEllipse(c.x - std::cos(a) * r * 0.45f - 0.8f, c.y + 0.05f * r - std::sin(a) * r * 0.25f - 0.6f, 1.6f, 1.2f);
    }
}

/* ---------------------------------------------------------------------------- SCHALL&RAUM's parts --- */
Image hammertone(int w, int h, float scale, Colour base, juce::uint32 seed, float ox, float oy, const std::vector<Print> &prints)
{
    const int W = (int)std::lround((float)w * scale), H = (int)std::lround((float)h * scale);
    Image img = swtd::picture(Image::ARGB, W, H, false);
    const float br = base.getFloatRed() * 255, bg = base.getFloatGreen() * 255, bb = base.getFloatBlue() * 255;
    const float cell = 9.5f;                                   /* (the craters' spacing, in panel units: a few mm) */
    /* the nearest crater: its depth and slope at a point (the paint pulled into a dimple, a rim where two meet) */
    auto crater = [&](float fx, float fy, float &hgt, float &gx, float &gy, float &rim, float &flake) {
        float u = fx / cell, v = fy / cell;
        int cx = (int)std::floor(u), cy = (int)std::floor(v);
        float d1 = 1e9f, d2 = 1e9f, bx = 0, by = 0, bsz = 1;
        juce::uint32 bh = 0;
        for (int j = -1; j <= 1; j++)
            for (int i = -1; i <= 1; i++) {
                juce::uint32 hh = hash2(cx + i, cy + j, seed);
                float px = (float)(cx + i) + 0.15f + 0.7f * hf(hh), py = (float)(cy + j) + 0.15f + 0.7f * hf(hh * 2654435761u + 1u);
                float dx = u - px, dy = v - py, d = dx * dx + dy * dy;
                if (d < d1) { d2 = d1; d1 = d; bx = dx; by = dy; bh = hh; bsz = 0.55f + 0.5f * hf(hh * 40503u + 7u); }
                else if (d < d2) d2 = d;
            }
        float R = 0.62f * bsz;
        float q = 1.0f - d1 / (R * R);
        float depth = 0.55f + 0.5f * hf(bh * 97u + 3u);
        if (q > 0) {
            hgt = -depth * q * q;
            gx = 4.0f * depth * q * bx / (R * R) / cell;
            gy = 4.0f * depth * q * by / (R * R) / cell;
        } else { hgt = 0; gx = gy = 0; }
        rim = 1.0f - smooth(0.0f, 0.12f, std::sqrt(d2) - std::sqrt(d1));
        flake = hf(hash2((int)(fx * 2.3f), (int)(fy * 2.3f), seed + 77));
    };
    std::vector<juce::PixelARGB> px((size_t)W * (size_t)H);
    parallelRows(H, [&](int y0, int y1) {
        for (int y = y0; y < y1; y++)
            for (int x = 0; x < W; x++) {
                float fx = ((float)x + 0.5f) / scale, fy = ((float)y + 0.5f) / scale;
                float hg, gx, gy, rim, flake;
                crater(fx, fy, hg, gx, gy, rim, flake);
                /* (and the fine orange peel of the paint over it all) */
                float pe = 0.25f;
                float p0 = vnoise(fx * 1.1f, fy * 1.1f, seed + 5), px1 = vnoise((fx + pe) * 1.1f, fy * 1.1f, seed + 5), py1 = vnoise(fx * 1.1f, (fy + pe) * 1.1f, seed + 5);
                V3 n = norm3({ -gx * 0.55f - (px1 - p0) / pe * 0.025f, -gy * 0.55f - (py1 - p0) / pe * 0.025f, 1.0f });
                float oil = prints.empty() ? 0.0f : oilAt(prints, fx, fy);
                Lit L = litAt(fx + ox, fy + oy);
                float diff = std::max(0.0f, dot3(n, L.l)), nh = std::max(0.0f, dot3(n, L.hv));
                /* the enamel: glossy, its metal flakes glinting where they face the lamp; the craters' floors darker */
                float spec = (0.07f + 0.4f * oil) * std::pow(nh, 40.0f + 200.0f * oil) * L.att + 0.03f * std::pow(nh, 8.0f) * L.att;
                spec += (flake > 0.95f ? 0.18f : 0.0f) * std::pow(nh, 24.0f) * L.att;
                float slow = (vnoise(fx * 0.006f, fy * 0.006f, seed + 9) - 0.5f) * 0.07f;
                float k = (0.6f + 0.5f * diff * L.att) * (1.0f + 0.12f * hg + 0.03f * rim + slow) * (1.0f - 0.04f * oil);
                float s255 = spec * 255.0f;
                px[(size_t)y * (size_t)W + (size_t)x] = juce::PixelARGB(255, c8(br * k + s255), c8(bg * k + s255 * 0.98f), c8(bb * k + s255 * 0.92f));
            }
    });
    copyOut(img, px, W, H);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(scale));
    dust(g, (float)w, (float)h, seed * 17u + 3u, 1300.0f, Colour(0xffc9c4b6));
    return img;
}

/* the GR meter's law: a needle swings with the voltage, as on a VU (0 dB of gain reduction: at rest, on the right) */
static float grPos(float gr) { return std::pow(10.0f, -gr / 20.0f); }
static float vuAngle(float v) { return (-0.78f + 1.56f * juce::jlimit(-0.02f, 1.04f, v)); }

Image vuFace(float w, float h, float scale, juce::uint32 seed)
{
    const int W = (int)std::ceil(w * scale), H = (int)std::ceil(h * scale);
    Image img = swtd::picture(Image::ARGB, W, H, true);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(scale));
    Rng r(seed);
    /* the card: cream, yellowed toward the edges, lit warm from below by its bulb */
    juce::ColourGradient card(Colour(0xfff7ecc9), w * 0.5f, h * 0.95f, Colour(0xffcdb98a), w * 0.5f, -h * 0.2f, true);
    g.setGradientFill(card); g.fillRect(0.0f, 0.0f, w, h);
    juce::ColourGradient bulb(Colour(0x55ffb54a), w * 0.5f, h * 1.05f, Colour(0x00ffb54a), w * 0.5f, h * 0.25f, true);
    g.setGradientFill(bulb); g.fillRect(0.0f, 0.0f, w, h);
    for (int i = 0; i < 260; i++) {                                     /* the paper's fibres and age */
        float x = r.next() * w, y = r.next() * h;
        g.setColour(Colour(0xff8a7348).withAlpha(0.03f + 0.05f * r.next()));
        g.fillEllipse(x, y, 0.5f + r.next() * 1.6f, 0.4f + r.next());
    }
    P2 pv(w * 0.5f, h * 1.02f);                                          /* the needle's pivot (below the card) */
    float R0 = h * 0.74f;
    auto at = [&](float v, float rad) { float a = vuAngle(v); return P2(pv.x + std::sin(a) * rad, pv.y - std::cos(a) * rad); };
    /* the arc, the red part (heavy reduction), the ticks and the numbers */
    juce::Path arc;
    arc.addCentredArc(pv.x, pv.y, R0, R0, 0.0f, vuAngle(0.0f), vuAngle(1.0f), true);
    g.setColour(Colour(0xff1d1a14)); g.strokePath(arc, juce::PathStrokeType(1.3f));
    juce::Path red;
    red.addCentredArc(pv.x, pv.y, R0 + 3.0f, R0 + 3.0f, 0.0f, vuAngle(grPos(20.0f)), vuAngle(grPos(10.0f)), true);
    g.setColour(Colour(0xffc0281c)); g.strokePath(red, juce::PathStrokeType(5.0f));
    const float marks[] = { 0, 1, 2, 3, 5, 7, 10, 20 };
    g.setFont(juce::FontOptions(h * 0.12f, juce::Font::bold));
    for (float m : marks) {
        float v = grPos(m);
        P2 a = at(v, R0), b = at(v, R0 + 9.0f);
        g.setColour(m >= 10 ? Colour(0xffb0241a) : Colour(0xff1d1a14));
        g.drawLine(a.x, a.y, b.x, b.y, 1.4f);
        P2 t = at(v, R0 + 18.0f);
        g.drawText(juce::String((int)m), juce::Rectangle<float>(t.x - 12, t.y - 7, 24, 14), juce::Justification::centred);
    }
    for (float m = 0.5f; m < 10.0f; m += 0.5f) {
        bool skip = false;
        for (float k : marks) if (std::abs(k - m) < 0.01f) skip = true;
        if (skip || (m > 3.0f && std::fmod(m, 1.0f) > 0.1f)) continue;
        P2 a = at(grPos(m), R0), b = at(grPos(m), R0 + 5.0f);
        g.setColour(Colour(0xff1d1a14)); g.drawLine(a.x, a.y, b.x, b.y, 0.8f);
    }
    g.setColour(Colour(0xff1d1a14));
    g.setFont(juce::FontOptions(h * 0.15f, juce::Font::bold));
    g.drawText("GR", juce::Rectangle<float>(w * 0.08f, h * 0.48f, w * 0.3f, h * 0.2f), juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(h * 0.09f));
    g.drawText("dB", juce::Rectangle<float>(w * 0.62f, h * 0.5f, w * 0.3f, h * 0.18f), juce::Justification::centredRight);
    /* the shadow of the bezel's lip on the card, top and left (the lamp is up there) */
    juce::ColourGradient lip(Colour(0x60000000), 0, 0, Colour(0x00000000), 0, h * 0.16f, false);
    g.setGradientFill(lip); g.fillRect(0.0f, 0.0f, w, h * 0.16f);
    juce::ColourGradient lip2(Colour(0x40000000), 0, 0, Colour(0x00000000), w * 0.08f, 0, false);
    g.setGradientFill(lip2); g.fillRect(0.0f, 0.0f, w * 0.08f, h);
    return img;
}

/* STR34M1X: the loudness meter's card - a VU's law, 0 at the platform's target (-20 .. +3 LU), the red part over it */
float luPos(float lu) { return 0.708f * std::pow(10.0f, juce::jlimit(-24.0f, 4.0f, lu) / 20.0f); }
Image vuFaceLU(float w, float h, float scale, juce::uint32 seed)
{
    const int W = (int)std::ceil(w * scale), H = (int)std::ceil(h * scale);
    Image img = swtd::picture(Image::ARGB, W, H, true);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(scale));
    Rng r(seed);
    juce::ColourGradient card(Colour(0xfff7ecc9), w * 0.5f, h * 0.95f, Colour(0xffcdb98a), w * 0.5f, -h * 0.2f, true);
    g.setGradientFill(card); g.fillRect(0.0f, 0.0f, w, h);
    juce::ColourGradient bulb(Colour(0x55ffb54a), w * 0.5f, h * 1.05f, Colour(0x00ffb54a), w * 0.5f, h * 0.25f, true);
    g.setGradientFill(bulb); g.fillRect(0.0f, 0.0f, w, h);
    for (int i = 0; i < 300; i++) {
        float x = r.next() * w, y = r.next() * h;
        g.setColour(Colour(0xff8a7348).withAlpha(0.03f + 0.05f * r.next()));
        g.fillEllipse(x, y, 0.5f + r.next() * 1.6f, 0.4f + r.next());
    }
    P2 pv(w * 0.5f, h * 1.02f);
    float R0 = h * 0.74f;
    auto at = [&](float v, float rad) { float a = vuAngle(v); return P2(pv.x + std::sin(a) * rad, pv.y - std::cos(a) * rad); };
    juce::Path arc;
    arc.addCentredArc(pv.x, pv.y, R0, R0, 0.0f, vuAngle(luPos(-20.0f)), vuAngle(luPos(3.0f)), true);
    g.setColour(Colour(0xff1d1a14)); g.strokePath(arc, juce::PathStrokeType(1.3f));
    juce::Path red;
    red.addCentredArc(pv.x, pv.y, R0 + 3.0f, R0 + 3.0f, 0.0f, vuAngle(luPos(0.0f)), vuAngle(luPos(3.0f)), true);
    g.setColour(Colour(0xffc0281c)); g.strokePath(red, juce::PathStrokeType(5.0f));
    const float marks[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
    g.setFont(juce::FontOptions(h * 0.105f, juce::Font::bold));
    for (float m : marks) {
        float v = luPos(m);
        P2 a = at(v, R0), b = at(v, R0 + 9.0f);
        g.setColour(m > 0 ? Colour(0xffb0241a) : Colour(0xff1d1a14));
        g.drawLine(a.x, a.y, b.x, b.y, 1.4f);
        if (m == -1 || m == 1 || m == -2 || m == -7 || m == 2) continue;  /* (no room for every number up there) */
        P2 t = at(v, R0 + 19.0f);
        g.drawText(m > 0 ? "+" + juce::String((int)m) : juce::String((int)m), juce::Rectangle<float>(t.x - 14, t.y - 7, 28, 14), juce::Justification::centred);
    }
    for (float m = -15.0f; m < 3.0f; m += 1.0f) {
        bool skip = false;
        for (float k : marks) if (std::abs(k - m) < 0.01f) skip = true;
        if (skip || (m < -10.0f && std::fmod(-m, 5.0f) > 0.1f)) continue;
        P2 a = at(luPos(m), R0), b = at(luPos(m), R0 + 5.0f);
        g.setColour(Colour(0xff1d1a14)); g.drawLine(a.x, a.y, b.x, b.y, 0.8f);
    }
    g.setColour(Colour(0xff1d1a14));
    g.setFont(juce::FontOptions(h * 0.15f, juce::Font::bold));
    g.drawText("LU", juce::Rectangle<float>(w * 0.08f, h * 0.5f, w * 0.3f, h * 0.2f), juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(h * 0.075f, juce::Font::bold));
    g.drawText("0 = TARGET", juce::Rectangle<float>(w * 0.55f, h * 0.53f, w * 0.38f, h * 0.14f), juce::Justification::centredRight);
    juce::ColourGradient lip(Colour(0x60000000), 0, 0, Colour(0x00000000), 0, h * 0.16f, false);
    g.setGradientFill(lip); g.fillRect(0.0f, 0.0f, w, h * 0.16f);
    juce::ColourGradient lip2(Colour(0x40000000), 0, 0, Colour(0x00000000), w * 0.08f, 0, false);
    g.setGradientFill(lip2); g.fillRect(0.0f, 0.0f, w * 0.08f, h);
    return img;
}

void vuNeedle(juce::Graphics &g, juce::Rectangle<float> r, float v)
{
    P2 pv(r.getCentreX(), r.getY() + r.getHeight() * 1.02f);
    float a = vuAngle(v), len = r.getHeight() * 0.86f;
    P2 tip(pv.x + std::sin(a) * len, pv.y - std::cos(a) * len), mid(pv.x + std::sin(a) * len * 0.3f, pv.y - std::cos(a) * len * 0.3f);
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    /* its shadow on the card (it floats a little above it), then the needle: thin, black, a red tip */
    g.setColour(Colour(0x40000000)); g.drawLine(mid.x + 2.5f, mid.y + 3.0f, tip.x + 2.5f, tip.y + 3.0f, 1.6f);
    g.setColour(Colour(0xff151311)); g.drawLine(mid.x, mid.y, tip.x, tip.y, 1.3f);
    P2 t2(pv.x + std::sin(a) * len * 0.82f, pv.y - std::cos(a) * len * 0.82f);
    g.setColour(Colour(0xffb8251a)); g.drawLine(t2.x, t2.y, tip.x, tip.y, 1.4f);
    /* the pivot's black cover along the bottom */
    juce::Path cover;
    cover.addCentredArc(pv.x, pv.y, r.getHeight() * 0.3f, r.getHeight() * 0.3f, 0.0f, -1.2f, 1.2f, true);
    cover.lineTo(pv.x + r.getHeight() * 0.3f, r.getBottom() + 2);
    cover.lineTo(pv.x - r.getHeight() * 0.3f, r.getBottom() + 2);
    cover.closeSubPath();
    juce::ColourGradient cg(Colour(0xff2b2a28), pv.x, pv.y - r.getHeight() * 0.3f, Colour(0xff0a0a09), pv.x, r.getBottom(), false);
    g.setGradientFill(cg); g.fillPath(cover);
    g.setColour(Colour(0x30ffffff)); g.strokePath(cover, juce::PathStrokeType(0.6f));
}

void vuGlass(juce::Graphics &g, juce::Rectangle<float> r, juce::uint32 seed)
{
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    /* the lamp in the glass: one soft band, top left, as a window would show it - nothing over the rest */
    juce::Path band;
    band.startNewSubPath(r.getX() - 10, r.getY());
    band.lineTo(r.getX() + r.getWidth() * 0.42f, r.getY());
    band.lineTo(r.getX() + r.getWidth() * 0.18f, r.getBottom());
    band.lineTo(r.getX() - 10, r.getBottom());
    band.closeSubPath();
    juce::ColourGradient bg(Colour(0x2affffff), r.getX(), r.getY(), Colour(0x00ffffff), r.getX() + r.getWidth() * 0.36f, r.getY() + r.getHeight() * 0.6f, false);
    g.setGradientFill(bg); g.fillPath(band);
    g.setColour(Colour(0x20ffffff)); g.drawLine(r.getX() + 3, r.getY() + 2.0f, r.getRight() - 3, r.getY() + 2.0f, 0.8f);
    Rng rn(seed);
    for (int i = 0; i < 34; i++) {                                     /* dust on the glass, more at the bottom */
        float x = r.getX() + rn.next() * r.getWidth(), y = r.getY() + std::sqrt(rn.next()) * r.getHeight(), s = 0.3f + rn.next() * 0.9f;
        g.setColour(Colour(0xfff0ece2).withAlpha(0.12f + 0.3f * rn.next()));
        g.fillEllipse(x, y, s, s);
    }
}

void jewel(juce::Graphics &g, P2 c, float r, float on, Colour col, juce::uint32 seed)
{
    on = juce::jlimit(0.0f, 1.0f, on);
    Rng rn(seed);
    /* the chrome bezel: a knurled ring on the panel, its shadow away from the lamp */
    g.setColour(Colour(0x80000000)); g.fillEllipse(c.x - r * 1.45f + 2, c.y - r * 1.45f + 3, r * 2.9f, r * 2.9f);
    juce::ColourGradient bz(Colour(0xfff1f2f3), c.x - r, c.y - r * 1.3f, Colour(0xff35373a), c.x + r, c.y + r * 1.3f, false);
    bz.addColour(0.45, Colour(0xff9b9ea2)); bz.addColour(0.62, Colour(0xff5d6064));
    g.setGradientFill(bz); g.fillEllipse(c.x - r * 1.4f, c.y - r * 1.4f, r * 2.8f, r * 2.8f);
    for (int i = 0; i < 36; i++) {
        float a = (float)i / 36.0f * 2.0f * PI;
        g.setColour(Colour(0x28000000));
        g.drawLine(c.x + std::cos(a) * r * 1.18f, c.y + std::sin(a) * r * 1.18f, c.x + std::cos(a) * r * 1.38f, c.y + std::sin(a) * r * 1.38f, 0.7f);
    }
    g.setColour(Colour(0xff0b0b0b)); g.fillEllipse(c.x - r * 1.06f, c.y - r * 1.06f, r * 2.12f, r * 2.12f);
    /* the glow round it when lit */
    if (on > 0.01f)
        for (int i = 7; i >= 1; i--) {
            float e = r * 1.4f + (float)i * 2.4f;
            g.setColour(col.withAlpha(0.04f * on));
            g.fillEllipse(c.x - e, c.y - e, 2 * e, 2 * e);
        }
    /* the dome: facets, each lit its own way, the colour deep when off and burning when on */
    Colour off = col.withMultipliedBrightness(0.28f).withMultipliedSaturation(0.85f);
    Colour lit = col.interpolatedWith(Colour(0xfffff1e4), 0.35f);
    const int F = 12;
    for (int ring = 0; ring < 2; ring++)
        for (int i = 0; i < F; i++) {
            float a0 = ((float)i + (ring ? 0.5f : 0.0f)) / F * 2 * PI, a1 = a0 + 2 * PI / F;
            float r0 = ring ? r * 0.45f : r * 0.98f, r1 = ring ? 0.0f : r * 0.45f;
            juce::Path f;
            f.startNewSubPath(c.x + std::cos(a0) * r0, c.y + std::sin(a0) * r0);
            f.lineTo(c.x + std::cos(a1) * r0, c.y + std::sin(a1) * r0);
            f.lineTo(c.x + std::cos((a0 + a1) * 0.5f) * r1, c.y + std::sin((a0 + a1) * 0.5f) * r1);
            f.closeSubPath();
            float face = 0.5f + 0.5f * std::cos((a0 + a1) * 0.5f + 2.4f);     /* (toward the lamp, top left) */
            float k = 0.55f + 0.5f * face + 0.15f * rn.bi() + (ring ? 0.25f : 0.0f);
            g.setColour(off.interpolatedWith(lit, on).withMultipliedBrightness(juce::jlimit(0.3f, 1.6f, k)));
            g.fillPath(f);
            g.setColour(Colour(0x30000000)); g.strokePath(f, juce::PathStrokeType(0.35f));
        }
    if (on > 0.01f) {
        juce::ColourGradient core(Colour(0xfffff8f0).withAlpha(0.75f * on), c.x, c.y, col.withAlpha(0.0f), c.x + r * 0.8f, c.y, true);
        g.setGradientFill(core); g.fillEllipse(c.x - r * 0.8f, c.y - r * 0.8f, r * 1.6f, r * 1.6f);
    }
    g.setColour(Colour(0xa0ffffff)); g.fillEllipse(c.x - r * 0.55f, c.y - r * 0.62f, r * 0.42f, r * 0.26f);
}

void neon(juce::Graphics &g, P2 c, float r, float on, juce::uint32 seed)
{
    on = juce::jlimit(0.0f, 1.0f, on);
    Rng rn(seed);
    /* the window: a chrome ring, dark glass behind it */
    g.setColour(Colour(0x80000000)); g.fillEllipse(c.x - r * 1.3f + 2, c.y - r * 1.3f + 3, r * 2.6f, r * 2.6f);
    juce::ColourGradient bz(Colour(0xffeceeef), c.x - r, c.y - r * 1.2f, Colour(0xff3b3d40), c.x + r, c.y + r * 1.2f, false);
    bz.addColour(0.5, Colour(0xff8f9296));
    g.setGradientFill(bz); g.fillEllipse(c.x - r * 1.25f, c.y - r * 1.25f, r * 2.5f, r * 2.5f);
    juce::ColourGradient gl(Colour(0xff1c1712), c.x - r * 0.3f, c.y - r * 0.3f, Colour(0xff050403), c.x + r, c.y + r, true);
    g.setGradientFill(gl); g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path win; win.addEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    g.reduceClipRegion(win);
    /* the glow fills the window warm */
    if (on > 0.01f) {
        juce::ColourGradient warm(Colour(0xffff7a2a).withAlpha(0.55f * on), c.x, c.y, Colour(0x00ff5a10), c.x + r, c.y, true);
        g.setGradientFill(warm); g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    }
    /* the bulb: a glass capsule, two electrodes, the orange gas glowing round them */
    auto cap = juce::Rectangle<float>(r * 0.9f, r * 1.5f).withCentre(c);
    g.setColour(Colour(0x35ffffff)); g.drawRoundedRectangle(cap, r * 0.45f, 0.8f);
    for (int k = 0; k < 2; k++) {
        float x = c.x + (k ? 0.14f : -0.14f) * r;
        g.setColour(Colour(0xff6e6458)); g.fillRect(x - 0.7f, c.y - r * 0.45f, 1.4f, r * 1.2f);
        if (on > 0.01f) {
            float flick = 0.85f + 0.15f * rn.next();
            for (int i = 5; i >= 1; i--) {
                g.setColour(Colour(0xffff8a3a).withAlpha(0.12f * on * flick));
                float e = (float)i * 1.3f;
                g.fillRoundedRectangle(x - 0.7f - e, c.y - r * 0.45f - e, 1.4f + 2 * e, r * 1.0f + 2 * e, e);
            }
            g.setColour(Colour(0xffffd2a0).withAlpha(on)); g.fillRect(x - 0.6f, c.y - r * 0.42f, 1.2f, r * 0.95f);
        }
    }
    g.setColour(Colour(0x55ffffff)); g.fillEllipse(c.x - r * 0.6f, c.y - r * 0.7f, r * 0.55f, r * 0.3f);
}

void engraved(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, const juce::Font &f, juce::Justification j, Colour fill)
{
    g.setFont(f);
    g.setColour(Colour(0x70ffffff)); g.drawText(t, r.translated(0.0f, 1.1f), j, false);   /* (the lower wall, lit) */
    g.setColour(Colour(0xa0000000)); g.drawText(t, r.translated(0.0f, -0.7f), j, false);  /* (the upper wall, in its shadow) */
    g.setColour(fill); g.drawText(t, r, j, false);
}


/* ------------------------------------------------------------------------------------ the pedal --- */
/* a chrome surface seen along its normal: what it mirrors (the dark room, the soft box over the desk, the lamp) */
static V3 envAt(V3 r, V3 toLamp)
{
    float v = 0.10f + 0.22f * std::max(0.0f, r.z) + 0.08f * (0.5f + 0.5f * std::sin(r.x * 5.0f + r.y * 3.0f));
    float box = smooth(0.62f, 0.84f, dot3(r, norm3({ -0.35f, -0.45f, 1.0f })));
    v += 1.3f * box;
    v += 0.55f * smooth(0.15f, 0.6f, dot3(r, norm3({ 0.8f, 0.5f, 0.6f })));          /* (a pale wall, right) */
    v += 0.35f * smooth(0.3f, 0.8f, dot3(r, norm3({ 0.1f, 0.9f, 0.4f })));           /* (the floor, lit, in front) */
    v += 4.0f * smooth(0.965f, 0.99f, dot3(r, toLamp));
    float cy = 0.06f * smooth(0.0f, 0.5f, -r.y);                                   /* (the cyan of the LEDs, a hint) */
    return { v, v + cy * 0.9f, v + cy };
}

Image footswitch(float scale, P2 at, bool down)
{
    if (imgCache == nullptr) imgCache = new std::map<juce::uint64, Image>();
    juce::uint64 key = (7ull << 60) ^ ((juce::uint64)(int)(scale * 8) << 48) ^ ((juce::uint64)(int)at.x << 24) ^ (juce::uint64)(int)at.y ^ (down ? 1ull << 58 : 0);
    if (auto it = imgCache->find(key); it != imgCache->end()) return it->second;
    const float K = 1.7f, U = 80.0f * K;                      /* (the picture: 136 x 136 units, the switch at its centre) */
    const int S = (int)std::ceil(U * scale);
    Image img = swtd::picture(Image::ARGB, S, S, true);
    std::vector<juce::PixelARGB> px((size_t)S * (size_t)S);
    Lit L0 = litAt(at.x, at.y);
    const float rot = 0.23f + 0.4f * hf(hash2((int)at.x, (int)at.y, 17u));
    const float press = down ? 1.0f : 0.0f;
    parallelRows(S, [&](int y0, int y1) {
        for (int y = y0; y < y1; y++)
            for (int x = 0; x < S; x++) {
                float r = 0, g = 0, b = 0, a = 0;
                for (int sy = 0; sy < 2; sy++)
                    for (int sx = 0; sx < 2; sx++) {
                        float fx = (((float)x + 0.25f + 0.5f * (float)sx) / scale - U * 0.5f) / K, fy = (((float)y + 0.25f + 0.5f * (float)sy) / scale - U * 0.5f) / K;
                        float cx = fx - 0.6f * press, cy = fy - 0.9f * press;        /* (the cap goes down: seen a little lower) */
                        float rc = std::sqrt(cx * cx + cy * cy), rr = std::sqrt(fx * fx + fy * fy);
                        /* the hex nut: its inradius 24, its corners chamfered */
                        float ang = std::atan2(fy, fx) - rot;
                        float sec = std::fmod(ang + 100.0f * PI / 3.0f, PI / 3.0f) - PI / 6.0f;
                        float hexR = 24.0f / std::cos(sec);
                        V3 n{ 0, 0, 1 };
                        V3 base{ 0, 0, 0 };
                        float metal = 0, cover = 1, ao = 1;
                        if (rc < 15.0f) {                                            /* the dome: polished chrome */
                            float R = 19.0f, h = std::sqrt(std::max(0.0f, R * R - rc * rc));
                            n = norm3({ cx / h, cy / h, 1.0f });
                            metal = 1;
                            ao = 1.0f - 0.25f * smooth(12.5f, 15.0f, rc);
                        } else if (rc < 17.0f) {                                     /* its skirt, knurled */
                            float k = std::sin(std::atan2(cy, cx) * 48.0f);
                            n = norm3({ cx / rc * 0.9f + k * 0.25f * -cy / rc, cy / rc * 0.9f + k * 0.25f * cx / rc, 0.55f });
                            metal = 1; ao = 0.55f;
                        } else if (rr < 18.6f) {                                     /* the gap: dark */
                            base = { 0.03f, 0.03f, 0.035f }; ao = 0.4f;
                        } else if (rr < std::min(hexR, 27.6f)) {                     /* the nut's top, its chamfer */
                            float edge = std::min(hexR, 27.6f) - rr;
                            if (edge < 2.2f) { float t = 1.0f - edge / 2.2f; n = norm3({ fx / rr * t * 0.9f, fy / rr * t * 0.9f, 1.0f }); }
                            else { float gr = 0.04f * vnoise(fx * 3.0f, fy * 3.0f, 9u); n = norm3({ gr, -gr, 1.0f }); }
                            metal = 0.82f;
                            ao = 1.0f - 0.35f * (1.0f - smooth(18.6f, 21.0f, rr));
                        } else if (rr < 31.0f) {                                     /* the washer: satin */
                            float ring = 0.5f + 0.5f * std::sin(rr * 9.0f);
                            n = norm3({ fx / rr * 0.08f, fy / rr * 0.08f, 1.0f });
                            metal = 0.36f + 0.08f * ring;
                            ao = 0.7f + 0.3f * smooth(27.0f, 30.0f, rr);
                        } else cover = 0;
                        if (cover <= 0) continue;
                        V3 toLamp = L0.l, eye = L0.eye;
                        float dn = dot3(eye, n);
                        V3 refl{ 2 * dn * n.x - eye.x, 2 * dn * n.y - eye.y, 2 * dn * n.z - eye.z };
                        V3 env = envAt(refl, toLamp);
                        float diff = std::max(0.0f, dot3(n, toLamp));
                        V3 col{ base.x + metal * env.x * 0.92f + (1 - metal) * 0.12f * diff, base.y + metal * env.y * 0.92f + (1 - metal) * 0.12f * diff,
                                base.z + metal * env.z * 0.95f + (1 - metal) * 0.13f * diff };
                        r += col.x * ao; g += col.y * ao; b += col.z * ao; a += 1;
                    }
                float k = a > 0 ? 1.0f / a : 0;
                auto tone = [](float v) { return c8(255.0f * (v / (1.0f + 0.6f * v))); };
                px[(size_t)y * (size_t)S + (size_t)x] = juce::PixelARGB(c8(a * 63.75f), tone(r * k), tone(g * k), tone(b * k));
            }
    });
    copyOut(img, px, S, S);
    /* its shadow under it, away from the lamp; drawn behind */
    Image out = swtd::picture(Image::ARGB, S, S, true);
    {
        juce::Graphics g(out);
        g.addTransform(juce::AffineTransform::scale(scale));
        float sx = -L0.l.x / L0.l.z * 14.0f, sy = -L0.l.y / L0.l.z * 14.0f;
        for (int i = 0; i < 12; i++) {
            float t = (float)i / 11.0f, rr = (31.0f + t * 9.0f) * K;
            g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.09f * (1.0f - t)));
            g.fillEllipse(U * 0.5f - rr + sx * (0.4f + t), U * 0.5f - rr + sy * (0.4f + t), rr * 2, rr * 2);
        }
    }
    {
        juce::Graphics g(out);
        g.setOpacity(1.0f);
        g.drawImageAt(img, 0, 0);
    }
    (*imgCache)[key] = out;
    return out;
}

Image velcro(int w, int h, float scale, juce::uint32 seed)
{
    const int W = (int)std::lround((float)w * scale), H = (int)std::lround((float)h * scale);
    Image img = swtd::picture(Image::ARGB, W, H, false);
    std::vector<juce::PixelARGB> px((size_t)W * (size_t)H);
    parallelRows(H, [&](int y0, int y1) {
        for (int y = y0; y < y1; y++)
            for (int x = 0; x < W; x++) {
                float fx = ((float)x + 0.5f) / scale, fy = ((float)y + 0.5f) / scale;
                /* the pedalboard's loop side: tiny fibres, every way, a little sheen where the lamp is */
                float f = 0.5f * vnoise(fx * 2.2f, fy * 0.7f, seed) + 0.3f * vnoise(fx * 0.8f, fy * 2.6f, seed + 1) + 0.2f * vnoise(fx * 5.0f, fy * 5.0f, seed + 2);
                Lit L = litAt(fx, fy);
                float k = 10.0f + 16.0f * f * f + 10.0f * L.att * smooth(0.55f, 0.9f, f);
                px[(size_t)y * (size_t)W + (size_t)x] = juce::PixelARGB(255, c8(k), c8(k * 1.03f), c8(k * 1.07f));
            }
    });
    copyOut(img, px, W, H);
    return img;
}

} // namespace sr_art
