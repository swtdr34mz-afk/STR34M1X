/* STR34M1X's engine, checked: the loudness against BS.1770's own figures, the platforms' gains, the reference's level
   matching, BASS LOST and MONO LOSS, every speaker simulation stable, the CPU. */
#include "../dsp/pocket.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } else { printf("ok:   "); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define FS 48000
#define SEC(x) ((int)((x) * FS))

static float *L, *R, *OL, *OR, *PL, *PR;
static void sine(float f, float al, float ar, int n) { for (int i = 0; i < n; i++) { float s = sinf(2.0f * 3.14159265f * f * i / FS); L[i] = al * s; R[i] = ar * s; } }
static double rms(const float *x, int a, int b) { double s = 0; for (int i = a; i < b; i++) s += (double)x[i] * x[i]; return sqrt(s / (b - a)); }
static void run(pk_t *e, const float *rl, const float *rr, int n)
{
    for (int i = 0; i < n; i += 512) { int m = n - i < 512 ? n - i : 512; pk_process(e, L + i, R + i, rl ? rl + i : 0, rr ? rr + i : 0, OL + i, OR + i, PL + i, PR + i, m); }
}

int main(void)
{
    const int N = SEC(20);
    L = malloc(sizeof(float) * N); R = malloc(sizeof(float) * N); OL = malloc(sizeof(float) * N); OR = malloc(sizeof(float) * N);
    PL = malloc(sizeof(float) * N); PR = malloc(sizeof(float) * N);
    pk_t *e = pk_new(FS);

    /* BS.1770: a 997 Hz sine at 0 dBFS in one channel reads -3.01 LUFS; at -20 dBFS in both channels -20.0 */
    sine(997, 0.1f, 0.1f, SEC(10)); run(e, 0, 0, SEC(10));
    CHECK(fabsf(pk_integrated(e) + 20.0f) < 0.15f, "integrated %.2f LUFS (want -20.00)", pk_integrated(e));
    CHECK(fabsf(pk_short_term(e) + 20.0f) < 0.15f, "short-term %.2f LUFS", pk_short_term(e));
    CHECK(fabsf(pk_momentary(e) + 20.0f) < 0.15f, "momentary %.2f LUFS", pk_momentary(e));
    CHECK(fabsf(pk_peak_db(e) + 20.0f) < 0.1f, "peak %.2f dBFS", pk_peak_db(e));
    pk_reset(e);
    sine(997, 1.0f, 0.0f, SEC(5)); run(e, 0, 0, SEC(5));
    CHECK(fabsf(pk_integrated(e) + 3.01f) < 0.15f, "one channel at 0 dBFS: %.2f LUFS (want -3.01)", pk_integrated(e));
    /* the gate: silence after the tone does not pull the integrated down */
    for (int i = 0; i < SEC(5); i++) { L[i] = R[i] = 0; }
    run(e, 0, 0, SEC(5));
    CHECK(fabsf(pk_integrated(e) + 3.01f) < 0.15f, "gated through silence: %.2f LUFS", pk_integrated(e));

    /* the platforms: the mix at -8 LUFS; Spotify turns it down 6 dB, Apple Music 8; a quiet mix (-20) is left alone
       by Spotify and turned up by Apple only as far as its peak allows */
    pk_reset(e);
    float a8 = powf(10.0f, -8.0f / 20.0f);
    sine(997, a8, a8, SEC(6)); run(e, 0, 0, SEC(6));
    pk_param(e, P_PLATFORM, PL_SPOTIFY); run(e, 0, 0, SEC(2));
    double g = 20 * log10(rms(OL, SEC(1.5), SEC(2)) / rms(L, SEC(1.5), SEC(2)));
    CHECK(fabs(g + 6.0) < 0.3, "Spotify: %.2f dB (want -6)", g);
    CHECK(fabs(rms(PL, SEC(1.5), SEC(2)) - rms(OL, SEC(1.5), SEC(2))) < 1e-4, "the phone gets the same");
    pk_param(e, P_PLATFORM, PL_APPLE); run(e, 0, 0, SEC(2));
    g = 20 * log10(rms(OL, SEC(1.5), SEC(2)) / rms(L, SEC(1.5), SEC(2)));
    CHECK(fabs(g + 8.0) < 0.3, "Apple Music: %.2f dB (want -8)", g);
    pk_param(e, P_PLATFORM, PL_TIKTOK);
    sine(18000, a8, a8, SEC(2)); run(e, 0, 0, SEC(2));
    g = 20 * log10(rms(OL, SEC(1.5), SEC(2)) / rms(L, SEC(1.5), SEC(2)));
    CHECK(g < -12.0, "TikTok cuts the top: 18 kHz %.1f dB", g);
    pk_reset(e); pk_param(e, P_PLATFORM, PL_SPOTIFY);
    sine(997, 0.1f, 0.1f, SEC(6)); run(e, 0, 0, SEC(6));
    g = 20 * log10(rms(OL, SEC(5), SEC(6)) / rms(L, SEC(5), SEC(6)));
    CHECK(fabs(g) < 0.05, "a quiet mix on Spotify: %.2f dB (left alone)", g);
    pk_param(e, P_PLATFORM, PL_APPLE); run(e, 0, 0, SEC(3));
    g = 20 * log10(rms(OL, SEC(2), SEC(3)) / rms(L, SEC(2), SEC(3)));
    CHECK(fabs(g - 4.0) < 0.3, "a quiet mix on Apple Music: %+.2f dB (want +4, up to -16)", g);
    pk_param(e, P_PLATFORM, PL_OFF);

    /* the reference: at -30 LUFS, the mix at -20: matched it plays 10 dB up */
    float *rl = malloc(sizeof(float) * N);
    for (int i = 0; i < SEC(4); i++) rl[i] = 0.1f * powf(10.0f, -10.0f / 20.0f) * sinf(2.0f * 3.14159265f * 997.0f * i / FS);
    float rlu = pk_measure(rl, rl, SEC(4), FS);
    CHECK(fabsf(rlu + 30.0f) < 0.3f, "the reference measured %.2f LUFS", rlu);
    pk_set_ref_loudness(e, rlu);
    pk_param(e, P_SOURCE, 1);
    sine(997, 0.1f, 0.1f, SEC(4)); run(e, rl, rl, SEC(4));
    g = 20 * log10(rms(OL, SEC(3), SEC(4)) / rms(rl, SEC(3), SEC(4)));
    CHECK(fabs(g - 10.0) < 0.3, "the reference matched: %+.2f dB", g);
    CHECK(fabsf(pk_integrated(e) + 20.0f) < 0.2f, "the meters stay on the mix: %.2f LUFS", pk_integrated(e));
    pk_param(e, P_SOURCE, 0);

    /* BASS LOST, MONO LOSS */
    pk_reset(e); sine(60, 0.3f, 0.3f, SEC(4)); run(e, 0, 0, SEC(4));
    CHECK(pk_bass_lost(e) > 0.85f, "60 Hz: bass lost %.0f %%", 100 * pk_bass_lost(e));
    pk_reset(e); sine(2000, 0.3f, 0.3f, SEC(4)); run(e, 0, 0, SEC(4));
    CHECK(pk_bass_lost(e) < 0.02f, "2 kHz: bass lost %.1f %%", 100 * pk_bass_lost(e));
    CHECK(pk_mono_loss(e) < 0.01f, "in phase: mono loss %.1f %%", 100 * pk_mono_loss(e));
    pk_reset(e); sine(500, 0.3f, -0.3f, SEC(4)); run(e, 0, 0, SEC(4));
    CHECK(pk_mono_loss(e) > 0.98f, "out of phase: mono loss %.0f %%", 100 * pk_mono_loss(e));
    pk_param(e, P_MONO, 1); run(e, 0, 0, SEC(2));
    CHECK(rms(OL, SEC(1), SEC(2)) < 1e-3, "MONO: out of phase cancels (%.5f)", rms(OL, SEC(1), SEC(2)));
    pk_param(e, P_MONO, 0);

    /* every speaker simulation stable, on noise; the phone never gets it */
    srand(7);
    for (int i = 0; i < N; i++) { L[i] = 0.5f * ((float)rand() / RAND_MAX - 0.5f); R[i] = 0.5f * ((float)rand() / RAND_MAX - 0.5f); }
    for (int s = 0; s < SIM_COUNT; s++) {
        pk_reset(e); pk_param(e, P_SIM, (float)s); run(e, 0, 0, SEC(3));
        double o = rms(OL, SEC(1), SEC(3)), ph = rms(PL, SEC(1), SEC(3)), in = rms(L, SEC(1), SEC(3));
        CHECK(isfinite(o) && o < in * 2.0 && o > in * 0.05, "SIM %d: out %.3f (in %.3f)", s, o, in);
        CHECK(fabs(ph - in) < in * 1e-4, "SIM %d: the phone untouched (%.6f)", s, ph);
    }
    pk_param(e, P_SIM, SIM_PHONE);
    pk_reset(e); sine(80, 0.3f, 0.3f, SEC(2)); run(e, 0, 0, SEC(2));
    g = 20 * log10(rms(OL, SEC(1), SEC(2)) / rms(L, SEC(1), SEC(2)));
    CHECK(g < -20.0, "PHONE sim: 80 Hz %.1f dB", g);
    pk_param(e, P_SIM, 0);

    /* bypass: the mix through, untouched */
    pk_param(e, P_BYPASS, 1); pk_param(e, P_PLATFORM, PL_SPOTIFY); pk_param(e, P_SIM, SIM_CAR);
    run(e, 0, 0, SEC(1));
    double d = 0; for (int i = 0; i < SEC(1); i++) d += fabs(OL[i] - L[i]);
    CHECK(d < 1e-6, "bypass: untouched");
    pk_param(e, P_BYPASS, 0);

    /* CPU: everything on */
    pk_param(e, P_PLATFORM, PL_TIKTOK); pk_param(e, P_SIM, SIM_CAR); pk_param(e, P_MONO, 1); pk_param(e, P_SOURCE, 1);
    clock_t t0 = clock(); run(e, rl, rl, SEC(4)); double cpu = (double)(clock() - t0) / CLOCKS_PER_SEC / 4.0 * 100.0;
    CHECK(cpu < 3.0, "CPU %.2f %% of one core", cpu);

    pk_free(e);
    free(L); free(R); free(OL); free(OR); free(PL); free(PR); free(rl);
    printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
