/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STR34M1X) */
#include "pocket.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI_F 3.14159265358979f

/* ------------------------------------------------------------------------------- parameters --- */
static const char *const C_SOURCE[2] = { "MIX", "REF" };
static const char *const C_PLATFORM[PL_COUNT] = { "OFF", "SPOTIFY", "YOUTUBE", "APPLE MUSIC", "TIKTOK", "INSTAGRAM" };
static const char *const C_SIM[SIM_COUNT] = { "OFF", "PHONE", "LAPTOP", "EARBUDS", "CAR" };

#define K(n, d) { n, PK_KNOB, 0, d, 0 }
#define C(n, c, d) { n, PK_CHOICE, (uint8_t)(sizeof(c) / sizeof(c[0])), d, c }
#define S(n, d) { n, PK_SWITCH, 0, d, 0 }
static const pk_param_t PARAMS[PK_NPARAM] = {
    C("SOURCE", C_SOURCE, 0), S("MONO", 0), C("PLATFORM", C_PLATFORM, PL_OFF), C("SPEAKER SIM", C_SIM, SIM_OFF),
    S("LEVEL MATCH", 1), K("REF TRIM", 0.5f), S("BYPASS", 0),
};

const pk_param_t *pk_param_info(int p) { return p < 0 || p >= PK_NPARAM ? 0 : &PARAMS[p]; }
float pk_param_max(int p)
{
    const pk_param_t *i = pk_param_info(p);
    return i && i->kind == PK_CHOICE ? (float)(i->count - 1) : 1.0f;
}
static float trim_db(float v) { return -12.0f + 24.0f * (v < 0 ? 0 : v > 1 ? 1 : v); }
void pk_value_text(int p, float v, char *out, int n)
{
    const pk_param_t *i = pk_param_info(p);
    if (!i) { snprintf(out, (size_t)n, "?"); return; }
    if (i->kind == PK_CHOICE) { int k = (int)lroundf(v); if (k < 0) k = 0; if (k >= i->count) k = i->count - 1; snprintf(out, (size_t)n, "%s", i->choice[k]); return; }
    if (i->kind == PK_SWITCH) { snprintf(out, (size_t)n, "%s", v > 0.5f ? "ON" : "OFF"); return; }
    if (p == P_REF_TRIM) { snprintf(out, (size_t)n, "%+.1f DB", trim_db(v)); return; }
    snprintf(out, (size_t)n, "%.2f", v);
}

/* the loudness each platform plays at (LUFS, integrated) - as they publish it or as it is commonly measured;
   TikTok and Instagram do not publish theirs */
static const float TARGET[PL_COUNT] = { 0.0f, -14.0f, -14.0f, -16.0f, -14.0f, -14.0f };
float pk_platform_target(int pl) { return pl > 0 && pl < PL_COUNT ? TARGET[pl] : 0.0f; }
const char *pk_platform_name(int pl) { return pl >= 0 && pl < PL_COUNT ? C_PLATFORM[pl] : "?"; }

/* ---------------------------------------------------------------------------------- filters --- */
typedef struct { float b0, b1, b2, a1, a2; } bq_c;
typedef struct { float z1, z2; } bq_s;
static inline float bq(const bq_c *c, bq_s *s, float x)
{
    float y = c->b0 * x + s->z1;
    s->z1 = c->b1 * x - c->a1 * y + s->z2;
    s->z2 = c->b2 * x - c->a2 * y;
    return y;
}
static bq_c bq_norm(double b0, double b1, double b2, double a0, double a1, double a2)
{
    bq_c c = { (float)(b0 / a0), (float)(b1 / a0), (float)(b2 / a0), (float)(a1 / a0), (float)(a2 / a0) };
    return c;
}
static const bq_c BQ_THRU = { 1, 0, 0, 0, 0 };
static bq_c rbj(int type, double fs, double f, double q, double gainDb)
{
    if (f >= fs * 0.49) f = fs * 0.49;
    double w = 2.0 * 3.141592653589793 * f / fs, cw = cos(w), sw = sin(w), al = sw / (2.0 * q), A = pow(10.0, gainDb / 40.0);
    switch (type) {
    case 0: return bq_norm((1 - cw) / 2, 1 - cw, (1 - cw) / 2, 1 + al, -2 * cw, 1 - al);           /* low pass */
    case 1: return bq_norm((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + al, -2 * cw, 1 - al);        /* high pass */
    case 2: return bq_norm(1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);     /* peak */
    case 3: {                                                                                     /* low shelf */
        double s2 = 2 * sqrt(A) * al;
        return bq_norm(A * ((A + 1) - (A - 1) * cw + s2), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - s2),
                       (A + 1) + (A - 1) * cw + s2, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - s2);
    }
    default: return BQ_THRU;
    }
}

/* ------------------------------------------------------------------------------- the loudness --- */
#define HIST_BINS 760                     /* 0.1 LU each, from -70 to +6 LUFS */
#define SUB_MAX 32                        /* 100 ms blocks kept: 3.2 s (short-term is 3 s) */
typedef struct {
    bq_c k1, k2;                           /* the K weighting: a high shelf, then a high pass */
    bq_s s[2][2];
    double acc; int accN, subLen;
    double sub[SUB_MAX]; int subPos, subCount;
    uint32_t hCount[HIST_BINS]; double hSum[HIST_BINS];
    float momentary, shortTerm;
} loud_t;

static void loud_setup(loud_t *L, double fs)
{
    double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
    double K = tan(3.141592653589793 * f0 / fs), Vh = pow(10.0, G / 20.0), Vb = pow(Vh, 0.4996667741545416);
    double a0 = 1.0 + K / Q + K * K;
    L->k1 = bq_norm(Vh + Vb * K / Q + K * K, 2.0 * (K * K - Vh), Vh - Vb * K / Q + K * K, a0, 2.0 * (K * K - 1.0), 1.0 - K / Q + K * K);
    f0 = 38.13547087602444; Q = 0.5003270373238773; K = tan(3.141592653589793 * f0 / fs);
    a0 = 1.0 + K / Q + K * K;
    L->k2 = bq_norm(a0, -2.0 * a0, a0, a0, 2.0 * (K * K - 1.0), 1.0 - K / Q + K * K);
    L->subLen = (int)(fs * 0.1 + 0.5);
}
static void loud_reset_int(loud_t *L) { memset(L->hCount, 0, sizeof L->hCount); memset(L->hSum, 0, sizeof L->hSum); }
static void loud_reset(loud_t *L)
{
    memset(L->s, 0, sizeof L->s);
    L->acc = 0; L->accN = 0; L->subPos = 0; L->subCount = 0;
    L->momentary = L->shortTerm = -70.0f;
    loud_reset_int(L);
}
static float lufs_of(double ms) { return ms > 1e-12 ? (float)(-0.691 + 10.0 * log10(ms)) : -70.0f; }
static void loud_feed(loud_t *L, float l, float r)
{
    float a = bq(&L->k2, &L->s[0][1], bq(&L->k1, &L->s[0][0], l));
    float b = bq(&L->k2, &L->s[1][1], bq(&L->k1, &L->s[1][0], r));
    L->acc += (double)a * a + (double)b * b;
    if (++L->accN < L->subLen) return;
    L->sub[L->subPos] = L->acc / L->accN;
    L->subPos = (L->subPos + 1) % SUB_MAX;
    if (L->subCount < SUB_MAX) L->subCount++;
    L->acc = 0; L->accN = 0;
    double m = 0, st = 0; int nm = 0, ns = 0;
    for (int i = 1; i <= L->subCount && i <= 30; i++) {
        double v = L->sub[(L->subPos - i + SUB_MAX) % SUB_MAX];
        if (i <= 4) { m += v; nm++; }
        st += v; ns++;
    }
    L->momentary = nm == 4 ? lufs_of(m / 4.0) : -70.0f;
    L->shortTerm = ns >= 30 ? lufs_of(st / 30.0) : (ns >= 4 ? lufs_of(st / ns) : -70.0f);
    /* every 400 ms block, overlapping by 75 %, into the gating histogram */
    if (nm == 4) {
        float lk = lufs_of(m / 4.0);
        if (lk > -70.0f) {
            int bin = (int)((lk + 70.0f) * 10.0f);
            bin = bin < 0 ? 0 : bin >= HIST_BINS ? HIST_BINS - 1 : bin;
            L->hCount[bin]++; L->hSum[bin] += m / 4.0;
        }
    }
}
static float loud_integrated(const loud_t *L)
{
    double sum = 0; uint64_t n = 0;
    for (int i = 0; i < HIST_BINS; i++) { sum += L->hSum[i]; n += L->hCount[i]; }
    if (n == 0) return -70.0f;
    float rel = lufs_of(sum / (double)n) - 10.0f;              /* the relative gate */
    int from = (int)((rel + 70.0f) * 10.0f);
    if (from < 0) from = 0;
    sum = 0; n = 0;
    for (int i = from; i < HIST_BINS; i++) { sum += L->hSum[i]; n += L->hCount[i]; }
    return n ? lufs_of(sum / (double)n) : -70.0f;
}

/* --------------------------------------------------------------------------------- the engine --- */
struct pk_s {
    float fs;
    float p[PK_NPARAM];
    loud_t loud;
    /* the meters' own filters: BASS LOST splits at 150 Hz (two low passes, 24 dB/oct) */
    bq_c bassC; bq_s bassS[2];
    double eTot, eBass, eMid, eSide; float coef;
    float peak;
    float bassLost, monoLoss;
    /* the platform: its gain (smoothed) and the codec's top */
    float platGain, platGainTarget;
    bq_c codecC; bq_s codecS[2][2]; int codecOn;
    /* the reference */
    float refLufs, refGain, refGainTarget;
    /* the speaker simulation: up to five sections a channel */
    bq_c simC[5]; bq_s simS[2][5]; int simN; float simWidth, simGain;
    int simWas, platWas;
    float monoMix, monoMixTarget;   /* smoothed MONO, so the switch does not click */
    float srcMix, srcTarget;        /* smoothed SOURCE */
};

static void setup_sim(pk_t *e, int sim)
{
    double fs = e->fs;
    e->simN = 0; e->simWidth = 1.0f; e->simGain = 1.0f;
    memset(e->simS, 0, sizeof e->simS);
    switch (sim) {
    case SIM_PHONE:      /* one tiny speaker: nothing much below 350 Hz, a hard presence peak, no air */
        e->simC[0] = rbj(1, fs, 350, 0.707, 0); e->simC[1] = rbj(1, fs, 420, 0.9, 0);
        e->simC[2] = rbj(2, fs, 2800, 1.1, 6.0); e->simC[3] = rbj(0, fs, 9000, 0.8, 0); e->simC[4] = rbj(2, fs, 900, 1.4, -2.5);
        e->simN = 5; e->simWidth = 0.0f; e->simGain = 0.8f; break;
    case SIM_LAPTOP:     /* two small drivers: a little more bass, still thin, narrow */
        e->simC[0] = rbj(1, fs, 190, 0.707, 0); e->simC[1] = rbj(1, fs, 220, 0.9, 0);
        e->simC[2] = rbj(2, fs, 2400, 1.0, 3.5); e->simC[3] = rbj(0, fs, 14000, 0.7, 0); e->simC[4] = rbj(2, fs, 500, 1.2, 2.0);
        e->simN = 5; e->simWidth = 0.45f; e->simGain = 0.85f; break;
    case SIM_EARBUDS:    /* the cheap kind: bass boosted, a bright edge, sealed in the ear */
        e->simC[0] = rbj(1, fs, 40, 0.707, 0); e->simC[1] = rbj(3, fs, 110, 0.707, 4.0);
        e->simC[2] = rbj(2, fs, 3600, 1.4, 4.0); e->simC[3] = rbj(2, fs, 6500, 2.0, -3.0); e->simC[4] = rbj(0, fs, 16000, 0.7, 0);
        e->simN = 5; e->simWidth = 1.1f; e->simGain = 0.8f; break;
    case SIM_CAR:        /* a car's cabin: the low end boomy, a dip in the low mids, the top dull, narrow */
        e->simC[0] = rbj(1, fs, 35, 0.707, 0); e->simC[1] = rbj(3, fs, 90, 0.707, 6.0);
        e->simC[2] = rbj(2, fs, 180, 1.0, 3.0); e->simC[3] = rbj(2, fs, 450, 1.0, -3.5); e->simC[4] = rbj(0, fs, 11000, 0.7, 0);
        e->simN = 5; e->simWidth = 0.6f; e->simGain = 0.7f; break;
    default: break;
    }
}

static void setup(pk_t *e)
{
    loud_setup(&e->loud, e->fs);
    e->bassC = rbj(0, e->fs, 150, 0.707, 0);
    e->coef = 1.0f - expf(-1.0f / (1.5f * e->fs));          /* the BASS/MONO meters: ~1.5 s */
    e->codecC = rbj(0, e->fs, 15500, 0.707, 0);
    e->simWas = -1;
}

pk_t *pk_new(float rate)
{
    pk_t *e = (pk_t *)calloc(1, sizeof(pk_t));
    if (!e) return 0;
    e->fs = rate > 1000 ? rate : 44100;
    for (int i = 0; i < PK_NPARAM; i++) e->p[i] = PARAMS[i].def;
    e->refLufs = -70.0f; e->refGain = e->refGainTarget = 1.0f;
    e->platGain = e->platGainTarget = 1.0f;
    e->platWas = -1;
    setup(e);
    pk_reset(e);
    return e;
}
void pk_free(pk_t *e) { free(e); }
void pk_set_rate(pk_t *e, float rate) { e->fs = rate > 1000 ? rate : 44100; setup(e); pk_reset(e); }
void pk_reset(pk_t *e)
{
    loud_reset(&e->loud);
    memset(e->bassS, 0, sizeof e->bassS); memset(e->codecS, 0, sizeof e->codecS); memset(e->simS, 0, sizeof e->simS);
    e->eTot = e->eBass = e->eMid = e->eSide = 0; e->peak = 0; e->bassLost = e->monoLoss = 0;
    e->monoMix = e->monoMixTarget = e->p[P_MONO] > 0.5f ? 1.0f : 0.0f;
    e->srcMix = e->srcTarget = e->p[P_SOURCE] > 0.5f ? 1.0f : 0.0f;
}
void pk_reset_integrated(pk_t *e) { loud_reset_int(&e->loud); e->peak = 0; }
void pk_param(pk_t *e, int p, float v) { if (p >= 0 && p < PK_NPARAM) e->p[p] = v; }
void pk_set_ref_loudness(pk_t *e, float lufs) { e->refLufs = lufs; }

static float db2g(float d) { return powf(10.0f, d / 20.0f); }
static float g2db(float g) { return g > 1e-9f ? 20.0f * log10f(g) : -180.0f; }

/* the platform's gain for the mix as measured now: down to the target; Apple Music's Sound Check also up, as far as
   the peak allows (it does not limit) */
static float platform_gain_db(const pk_t *e, int pl)
{
    if (pl <= PL_OFF || pl >= PL_COUNT) return 0.0f;
    float lu = loud_integrated(&e->loud);
    if (lu <= -69.0f) lu = e->loud.shortTerm;
    if (lu <= -69.0f) return 0.0f;
    float g = TARGET[pl] - lu;
    if (pl == PL_APPLE) {
        float pk = g2db(e->peak);
        if (g > 0 && pk > -60.0f && g > -1.0f - pk) g = -1.0f - pk;
        if (g > 0 && pk <= -60.0f) g = 0;
        return g < -30 ? -30 : g;
    }
    return g > 0 ? 0 : (g < -30 ? -30 : g);
}

void pk_process(pk_t *e, const float *mixL, const float *mixR, const float *refL, const float *refR,
                float *outL, float *outR, float *phoneL, float *phoneR, int n)
{
    const int bypass = e->p[P_BYPASS] > 0.5f;
    const int pl = (int)lroundf(e->p[P_PLATFORM]);
    const int sim = bypass ? SIM_OFF : (int)lroundf(e->p[P_SIM]);
    if (sim != e->simWas) { setup_sim(e, sim); e->simWas = sim; }
    if (pl != e->platWas) { memset(e->codecS, 0, sizeof e->codecS); e->platWas = pl; }
    e->codecOn = pl == PL_TIKTOK || pl == PL_INSTAGRAM;
    e->monoMixTarget = (!bypass && e->p[P_MONO] > 0.5f) ? 1.0f : 0.0f;
    e->srcTarget = (!bypass && refL && e->p[P_SOURCE] > 0.5f) ? 1.0f : 0.0f;
    /* the gains, worked out once a block, smoothed per sample */
    e->platGainTarget = bypass ? 1.0f : db2g(platform_gain_db(e, pl));
    {
        float g = trim_db(e->p[P_REF_TRIM]);
        if (e->p[P_MATCH] > 0.5f && e->refLufs > -69.0f) {
            float lu = loud_integrated(&e->loud);
            if (lu <= -69.0f) lu = e->loud.shortTerm;
            if (lu > -69.0f) g += lu - e->refLufs;
        }
        g = g > 24 ? 24 : g < -40 ? -40 : g;
        e->refGainTarget = db2g(g);
    }
    const float sm = 1.0f - expf(-1.0f / (0.03f * e->fs));
    for (int i = 0; i < n; i++) {
        float l = mixL[i], r = mixR ? mixR[i] : l;
        /* the meters: the mix itself */
        loud_feed(&e->loud, l, mixR ? r : 0.0f);   /* (a mono track: one channel, as BS.1770 counts it) */
        float al = fabsf(l), ar = fabsf(r);
        e->peak = fmaxf(e->peak, fmaxf(al, ar));
        {
            float m = 0.5f * (l + r), s = 0.5f * (l - r);
            float lo = bq(&e->bassC, &e->bassS[1], bq(&e->bassC, &e->bassS[0], m));
            double c = e->coef;
            e->eTot += c * ((double)m * m + (double)s * s - e->eTot);
            e->eBass += c * ((double)lo * lo - e->eBass);
            e->eMid += c * ((double)m * m - e->eMid);
            e->eSide += c * ((double)s * s - e->eSide);
        }
        if (bypass) { outL[i] = l; outR[i] = r; if (phoneL) { phoneL[i] = l; phoneR[i] = r; } continue; }
        /* the source */
        e->srcMix += sm * (e->srcTarget - e->srcMix);
        e->refGain += sm * (e->refGainTarget - e->refGain);
        if (refL && e->srcMix > 1e-5f) {
            float rl = refL[i] * e->refGain, rr = (refR ? refR[i] : refL[i]) * e->refGain;
            l += e->srcMix * (rl - l); r += e->srcMix * (rr - r);
        }
        /* the platform */
        e->platGain += sm * (e->platGainTarget - e->platGain);
        l *= e->platGain; r *= e->platGain;
        if (e->codecOn) {
            l = bq(&e->codecC, &e->codecS[0][1], bq(&e->codecC, &e->codecS[0][0], l));
            r = bq(&e->codecC, &e->codecS[1][1], bq(&e->codecC, &e->codecS[1][0], r));
        }
        /* mono */
        e->monoMix += sm * (e->monoMixTarget - e->monoMix);
        if (e->monoMix > 1e-5f) { float m = 0.5f * (l + r); l += e->monoMix * (m - l); r += e->monoMix * (m - r); }
        if (phoneL) { phoneL[i] = l; phoneR[i] = r; }
        /* the speaker simulation: the monitors only */
        if (e->simN) {
            for (int k = 0; k < e->simN; k++) { l = bq(&e->simC[k], &e->simS[0][k], l); r = bq(&e->simC[k], &e->simS[1][k], r); }
            float m = 0.5f * (l + r), s = 0.5f * (l - r) * e->simWidth;
            l = (m + s) * e->simGain; r = (m - s) * e->simGain;
        }
        outL[i] = l; outR[i] = r;
    }
    e->bassLost = e->eTot > 1e-10 ? (float)(e->eBass / e->eTot) : 0.0f;
    e->monoLoss = (e->eMid + e->eSide) > 1e-10 ? (float)(e->eSide / (e->eMid + e->eSide)) : 0.0f;
    if (e->bassLost > 1) e->bassLost = 1;
}

float pk_momentary(const pk_t *e) { return e->loud.momentary; }
float pk_short_term(const pk_t *e) { return e->loud.shortTerm; }
float pk_integrated(const pk_t *e) { return loud_integrated(&e->loud); }
float pk_peak_db(const pk_t *e) { return g2db(e->peak); }
float pk_bass_lost(const pk_t *e) { return e->bassLost; }
float pk_mono_loss(const pk_t *e) { return e->monoLoss; }
float pk_platform_gain_db(const pk_t *e) { return g2db(e->platGain); }
float pk_ref_gain_db(const pk_t *e) { return g2db(e->refGainTarget); }

float pk_measure(const float *l, const float *r, int n, float rate)
{
    loud_t *L = (loud_t *)calloc(1, sizeof(loud_t));
    if (!L) return -70.0f;
    loud_setup(L, rate > 1000 ? rate : 44100);
    loud_reset(L);
    for (int i = 0; i < n; i++) loud_feed(L, l[i], r ? r[i] : l[i]);
    float v = loud_integrated(L);
    free(L);
    return v;
}
