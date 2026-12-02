/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STR34M1X) */
/* STR34M1X's engine: what the mix bus sounds like elsewhere.
 *  - the source: the mix, or a reference track (REF), level-matched to the mix (MATCH) and trimmed
 *  - PLATFORM: what a streaming platform does to it on playback - its loudness normalisation (turned down to its
 *    target; Apple Music also up) and, for the social apps, the top their codec cuts away
 *  - MONO: the phone's single speaker (left and right summed)
 *  - SIM: a rough speaker simulation on the monitors only (a phone, a laptop, earbuds, a car) - for when no phone is
 *    at hand; the phone itself gets the signal without it
 *  - the meters, always of the mix (never the reference): loudness after ITU-R BS.1770 (momentary, short-term,
 *    integrated), the peak, how much of the energy lies below a phone speaker's range (BASS LOST) and how much
 *    vanishes when summed to mono (MONO LOSS).
 * Plain C, no allocation in pk_process. */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct pk_s pk_t;

enum {
    P_SOURCE,       /* 0 MIX, 1 REF */
    P_MONO,         /* switch */
    P_PLATFORM,     /* choice, PL_* */
    P_SIM,          /* choice, SIM_* */
    P_MATCH,        /* switch: the reference at the mix's loudness */
    P_REF_TRIM,     /* knob 0..1: -12 .. +12 dB on the reference */
    P_BYPASS,       /* switch: the host's bypass */
    PK_NPARAM
};

enum { PK_KNOB, PK_CHOICE, PK_SWITCH };
typedef struct {
    const char *name;
    uint8_t kind, count;
    float def;
    const char *const *choice;
} pk_param_t;

enum { PL_OFF, PL_SPOTIFY, PL_YOUTUBE, PL_APPLE, PL_TIKTOK, PL_INSTAGRAM, PL_COUNT };
enum { SIM_OFF, SIM_PHONE, SIM_LAPTOP, SIM_EARBUDS, SIM_CAR, SIM_COUNT };

const pk_param_t *pk_param_info(int p);
float pk_param_max(int p);
void pk_value_text(int p, float v, char *out, int n);
float pk_platform_target(int platform);          /* LUFS; 0 for OFF */
const char *pk_platform_name(int platform);

pk_t *pk_new(float rate);
void pk_free(pk_t *e);
void pk_set_rate(pk_t *e, float rate);
void pk_reset(pk_t *e);                           /* filters and meters */
void pk_reset_integrated(pk_t *e);
void pk_param(pk_t *e, int p, float v);           /* knobs 0..1, choices their index, switches 0/1 */
/* the reference's integrated loudness (measured when it is loaded); below -69: none */
void pk_set_ref_loudness(pk_t *e, float lufs);

/* mix in; ref may be NULL (no reference loaded); out: the monitors; phone: what goes to the phone (may be NULL) */
void pk_process(pk_t *e, const float *mixL, const float *mixR, const float *refL, const float *refR,
                float *outL, float *outR, float *phoneL, float *phoneR, int n);

/* the meters (of the mix) */
float pk_momentary(const pk_t *e);               /* LUFS, -70 when silent */
float pk_short_term(const pk_t *e);
float pk_integrated(const pk_t *e);
float pk_peak_db(const pk_t *e);                 /* the highest sample since the last reset of the integrated, dBFS */
float pk_bass_lost(const pk_t *e);               /* 0..1 of the energy below ~150 Hz (short-term) */
float pk_mono_loss(const pk_t *e);               /* 0..1 of the energy in the side signal (short-term) */
float pk_platform_gain_db(const pk_t *e);        /* what the platform does to the mix now (dB, 0 for OFF) */
float pk_ref_gain_db(const pk_t *e);             /* the reference's level matching plus trim (dB) */

/* measure a whole buffer's integrated loudness (for the reference; not real time) */
float pk_measure(const float *l, const float *r, int n, float rate);

#ifdef __cplusplus
}
#endif
