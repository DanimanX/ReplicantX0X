/*
 * ReplicantX0X - portable DSP core
 * rx_math.h : math helpers shared by the acid (303) and drum (909) engines.
 *
 * Rules for everything inside core/:
 *   - C99, no heap allocation, no OS calls, no globals that are not const
 *     tables filled once by rx_math_init().
 *   - Every state block is a plain struct so it can be placed in SDRAM /
 *     on-chip RAM of a soft-core (Replicant Card) or memcpy'd.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_MATH_H
#define RX_MATH_H

#include <stdint.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RX_PI      3.14159265358979323846f
#define RX_TWO_PI  6.28318530717958647692f
#define RX_HALF_PI 1.57079632679489661923f

#define RX_SINE_BITS 11
#define RX_SINE_SIZE (1 << RX_SINE_BITS)

extern float rx_sine_table[RX_SINE_SIZE + 1];

/* Fill the lookup tables. Idempotent, call once at boot. */
void rx_math_init(void);

static inline float rx_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline int rx_clampi(int x, int lo, int hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float rx_minf(float a, float b) { return a < b ? a : b; }
static inline float rx_maxf(float a, float b) { return a > b ? a : b; }

/* Rational tanh used by both original plugins (kept bit-compatible on purpose:
 * it is NOT bounded for |x| > 3, the filters rely on its exact curvature). */
static inline float rx_fast_tanh(float x)
{
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/* Bounded version for output stages / limiter. */
static inline float rx_sat(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    return rx_fast_tanh(x);
}

static inline float rx_diode_clip(float x)
{
    return x / sqrtf(1.0f + x * x);
}

static inline float rx_soft_clip(float x)
{
    if (x <= -1.5f) return -1.0f;
    if (x >=  1.5f) return  1.0f;
    return x - (4.0f / 27.0f) * (x * x * x);
}

/* phase in [0,1) -> sin(2*pi*phase), table + linear interpolation */
static inline float rx_sin01(float phase)
{
    float idx = phase * (float)RX_SINE_SIZE;
    int i = (int)idx;
    float frac = idx - (float)i;
    i &= (RX_SINE_SIZE - 1);
    return rx_sine_table[i] + frac * (rx_sine_table[i + 1] - rx_sine_table[i]);
}

static inline float rx_wrap01(float p)
{
    if (p >= 1.0f) p -= (float)(int)p;
    return p;
}

static inline float rx_midi_to_hz(float note)
{
    return 440.0f * exp2f((note - 69.0f) * (1.0f / 12.0f));
}

/* tan(x) Pade [3/2], accurate enough for x in [0, 1.35] */
static inline float rx_tan_approx(float x)
{
    const float x2 = x * x;
    return x * (15.0f - x2) / (15.0f - 6.0f * x2);
}

/* One-pole exponential decay coefficient so that env *= c gives exp(-t*rate). */
static inline float rx_decay_coeff(float rate_per_sec, float sr)
{
    return expf(-rate_per_sec / sr);
}

/* ---------------------------------------------------------------- noise */
typedef struct { uint32_t state; } rx_noise;

static inline void rx_noise_seed(rx_noise* n, uint32_t s)
{
    n->state = s ? s : 0x13379091u;
}

static inline float rx_noise_next(rx_noise* n)
{
    uint32_t s = n->state;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    n->state = s;
    return (float)(int32_t)s * (1.0f / 2147483648.0f);
}

/* ---------------------------------------------------- Chamberlin SVF
 * Same topology as Replicant909::AnalogSvf, but the coefficients are
 * computed once per trigger instead of every sample. */
typedef struct {
    float lp, bp, hp;
    float f, damp;
} rx_svf;

static inline void rx_svf_reset(rx_svf* s) { s->lp = s->bp = s->hp = 0.0f; }

static inline void rx_svf_set(rx_svf* s, float cutoff_hz, float q, float sr)
{
    float r = cutoff_hz / sr;
    if (r > 0.48f) r = 0.48f;
    s->f = 2.0f * sinf(RX_PI * r);
    s->damp = 1.0f / (q > 0.2f ? q : 0.2f);
}

static inline void rx_svf_tick(rx_svf* s, float in)
{
    s->hp = in - s->lp - s->damp * s->bp;
    s->bp += s->f * s->hp;
    s->lp += s->f * s->bp;
}

/* uint8 parameter (0..127) -> normalised float 0..1 */
static inline float rx_p01(uint8_t v)
{
    return (float)(v > 127 ? 127 : v) * (1.0f / 127.0f);
}

#ifdef __cplusplus
}
#endif

#endif /* RX_MATH_H */
