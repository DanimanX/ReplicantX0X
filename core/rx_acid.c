/*
 * ReplicantX0X - portable DSP core
 * rx_acid.c : TB-303 voice (port of Replicant303 DSP, JUCE-free, alloc-free)
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "rx_acid.h"

/* ------------------------------------------------------------ mapping */
float rx_acid_cutoff_hz(uint8_t v)
{
    /* JUCE NormalisableRange(25, 4500, skew 0.35): x = start + range * n^(1/skew) */
    const float n = rx_p01(v);
    return 25.0f + 4475.0f * powf(n, 1.0f / 0.35f);
}

float rx_acid_decay_sec(uint8_t v)
{
    const float n = rx_p01(v);
    return 0.20f + 2.30f * powf(n, 1.0f / 0.5f);
}

static float one_pole_hp_alpha(float fc, float sr)
{
    const float rc = 1.0f / (RX_TWO_PI * fc);
    const float dt = 1.0f / sr;
    return rc / (rc + dt);
}

/* ------------------------------------------------------------ setup */
void rx_acid_init(rx_acid_voice* v, float sample_rate)
{
    rx_acid_patch def;
    int i;

    rx_math_init();

    for (i = 0; i < (int)sizeof(*v); ++i)
        ((uint8_t*)v)[i] = 0;

    v->sr = sample_rate < 1000.0f ? 1000.0f : sample_rate;

    v->sqr_hp_coeff = one_pole_hp_alpha(25.0f, v->sr);  /* 303 square RC droop */
    v->f_hp_alpha   = one_pole_hp_alpha(40.0f, v->sr);  /* ladder feedback coupling */
    v->pre_hp_alpha = one_pole_hp_alpha(450.0f, v->sr); /* Rat pre high-pass */

    v->slide_coeff = 1.0f - expf(-(1.0f / v->sr) / 0.060f); /* 60 ms slide */

    /* fixed envelope constants (Envelope303) */
    v->c_accent  = expf(-(1.0f / v->sr) / 0.18f);
    v->c_hold    = expf(-(1.0f / v->sr) / 4.0f);
    v->c_release = expf(-(1.0f / v->sr) / 0.025f);

    v->tune_factor = 1.0f;
    v->bend_factor = 1.0f;
    v->target_hz = v->current_hz = 110.0f;
    v->last_note = 36;

    /* default patch = Replicant303 defaults */
    def.p[RX_AP_WAVE]   = 0;
    def.p[RX_AP_TUNE]   = 12;
    def.p[RX_AP_CUTOFF] = 68;
    def.p[RX_AP_RESO]   = 83;
    def.p[RX_AP_ENVMOD] = 76;
    def.p[RX_AP_DECAY]  = 56;
    def.p[RX_AP_ACCENT] = 89;
    def.p[RX_AP_DIST]   = RX_DIST_POCORAT;
    def.p[RX_AP_DRIVE]  = 64;
    def.p[RX_AP_TONE]   = 76;
    def.p[RX_AP_DMIX]   = 108;
    def.p[RX_AP_LEVEL]  = 100;
    def.p[RX_AP_PAN]    = 64;
    def.p[RX_AP_DELAY]  = 0;
    rx_acid_apply_patch(v, &def);
    rx_acid_reset(v);
}

void rx_acid_reset(rx_acid_voice* v)
{
    int i;
    v->phase = 0.0f;
    v->sqr_hp_state = 0.0f;
    for (i = 0; i < 4; ++i)
        v->s[i] = 0.0f;
    v->f_hp_state = 0.0f;
    v->vcf_env = v->vca_env = v->acc_env = 0.0f;
    v->gate = 0;
    v->pre_hp_state = v->post_lp_state = v->slew_state = 0.0f;
    v->stack_n = 0;
    v->target_hz = v->current_hz = 110.0f;
    v->bend_factor = 1.0f;
    v->slide_led = v->accent_led = 0;
}

void rx_acid_apply_patch(rx_acid_voice* v, const rx_acid_patch* patch)
{
    const uint8_t* p = patch->p;
    float decay, tone, cutoff_hz, rc, dt;

    v->wave        = p[RX_AP_WAVE] ? 1 : 0;
    v->tune_factor = exp2f(((float)rx_clampi(p[RX_AP_TUNE], 0, 24) - 12.0f) / 12.0f);

    v->base_cutoff = rx_clampf(rx_acid_cutoff_hz(p[RX_AP_CUTOFF]), 25.0f, 4800.0f);
    v->reso        = rx_p01(p[RX_AP_RESO]);
    v->k           = v->reso * 17.2f;
    v->drive       = 1.0f + v->reso * 0.4f;

    v->env_mod     = rx_p01(p[RX_AP_ENVMOD]);
    v->accent_amt  = rx_p01(p[RX_AP_ACCENT]);

    decay = rx_clampf(rx_acid_decay_sec(p[RX_AP_DECAY]), 0.15f, 2.8f);
    v->c_normal = expf(-(1.0f / v->sr) / decay);

    v->dist_type  = rx_clampi(p[RX_AP_DIST], 0, RX_DIST_COUNT - 1);
    v->dist_drive = rx_p01(p[RX_AP_DRIVE]);
    v->dist_mix   = rx_p01(p[RX_AP_DMIX]);

    tone = rx_p01(p[RX_AP_TONE]);
    cutoff_hz = 800.0f * powf(20.0f, tone);   /* 800 Hz .. 16 kHz */
    rc = 1.0f / (RX_TWO_PI * cutoff_hz);
    dt = 1.0f / v->sr;
    v->post_lp_alpha = dt / (rc + dt);
}

/* ------------------------------------------------------------ notes */
void rx_acid_note_on(rx_acid_voice* v, int note, int velocity)
{
    const int accented = velocity >= 100;
    const int legato = v->stack_n > 0;
    int i;

    note = rx_clampi(note, 0, 127);
    v->last_note = note;
    v->target_hz = rx_midi_to_hz((float)note);

    if (!legato) {
        v->current_hz = v->target_hz;
        v->slide_led = 0;
    } else {
        v->slide_led = 1;
    }
    v->accent_led = accented;

    /* Envelope303::noteOn */
    v->gate = 1;
    v->has_accent = accented;
    if (!legato) {
        v->vcf_env = 1.0f;
        v->vca_env = 1.0f;
        if (accented)
            v->acc_env = 1.0f;
    } else if (accented && v->acc_env < 0.2f) {
        v->acc_env = 0.8f;
    }

    /* push on note stack (drop oldest when full, remove duplicates) */
    for (i = 0; i < v->stack_n; ++i) {
        if (v->stack_note[i] == (uint8_t)note) {
            for (; i < v->stack_n - 1; ++i)
                v->stack_note[i] = v->stack_note[i + 1];
            v->stack_n--;
            break;
        }
    }
    if (v->stack_n == RX_ACID_STACK) {
        for (i = 0; i < RX_ACID_STACK - 1; ++i)
            v->stack_note[i] = v->stack_note[i + 1];
        v->stack_n--;
    }
    v->stack_note[v->stack_n++] = (uint8_t)note;
}

void rx_acid_note_off(rx_acid_voice* v, int note)
{
    int i, found = -1;
    for (i = 0; i < v->stack_n; ++i) {
        if (v->stack_note[i] == (uint8_t)note) {
            found = i;
            break;
        }
    }
    if (found < 0)
        return;
    for (i = found; i < v->stack_n - 1; ++i)
        v->stack_note[i] = v->stack_note[i + 1];
    v->stack_n--;

    if (v->stack_n == 0) {
        v->gate = 0;
        v->slide_led = 0;
        v->accent_led = 0;
    } else {
        v->target_hz = rx_midi_to_hz((float)v->stack_note[v->stack_n - 1]);
        v->slide_led = 1;
    }
}

void rx_acid_all_notes_off(rx_acid_voice* v)
{
    v->stack_n = 0;
    v->gate = 0;
    v->slide_led = 0;
    v->accent_led = 0;
}

void rx_acid_pitch_bend(rx_acid_voice* v, int value14)
{
    const float semi = ((float)(value14 - 8192) / 8192.0f) * 2.0f;
    v->bend_factor = exp2f(semi / 12.0f);
}

int rx_acid_is_active(const rx_acid_voice* v)
{
    return v->gate || v->vca_env > 0.0001f;
}

/* ------------------------------------------------------------ DSP */
static float poly_blep(float t, float dt)
{
    if (dt <= 0.0f)
        return 0.0f;
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static float osc_tick(rx_acid_voice* v, float hz)
{
    float f = hz * v->tune_factor;
    float dt;

    f = rx_clampf(f, 10.0f, v->sr * 0.45f);
    v->phase_inc = f / v->sr;

    v->phase += v->phase_inc;
    if (v->phase >= 1.0f)
        v->phase -= 1.0f;
    dt = v->phase_inc;

    if (v->wave == 0) {
        const float naive = 2.0f * v->phase - 1.0f;
        float curved = naive - 0.15f * (naive * naive - 1.0f);
        curved -= poly_blep(v->phase, dt);
        return curved * 0.95f;
    } else {
        float sq = (v->phase < 0.485f) ? 1.0f : -1.0f;
        float shifted = v->phase - 0.485f;
        float hp;
        sq += poly_blep(v->phase, dt);
        if (shifted < 0.0f)
            shifted += 1.0f;
        sq -= poly_blep(shifted, dt);
        hp = v->sqr_hp_coeff * (v->sqr_hp_state + sq);
        v->sqr_hp_state = hp - sq;
        return hp * 0.90f;
    }
}

static float ladder_tick(rx_acid_voice* v, float input, float env_val, float accent_val)
{
    const float octaves = (v->env_mod * env_val * 5.2f) + (accent_val * 2.2f);
    float fc = v->base_cutoff * exp2f(octaves);
    float g, sub_g, out = 0.0f;
    int step;

    fc = rx_clampf(fc, 25.0f, v->sr * 0.42f);
    g = rx_tan_approx(RX_PI * fc / v->sr);
    g = rx_clampf(g, 0.001f, 0.95f);
    sub_g = g * 0.5f;

    for (step = 0; step < 2; ++step) {
        const float fb = v->s[3];
        const float hp = v->f_hp_alpha * (v->f_hp_state + fb);
        float sat_fb, u, t0, t1, t2, t3;
        v->f_hp_state = hp - fb;

        sat_fb = rx_fast_tanh(v->k * hp);
        u = rx_fast_tanh((input * v->drive) - sat_fb);

        t0 = rx_fast_tanh(v->s[0]);
        v->s[0] = rx_clampf(v->s[0] + sub_g * (u - t0), -4.0f, 4.0f);
        t0 = rx_fast_tanh(v->s[0]);
        t1 = rx_fast_tanh(v->s[1]);
        v->s[1] = rx_clampf(v->s[1] + sub_g * (t0 - t1), -4.0f, 4.0f);
        t1 = rx_fast_tanh(v->s[1]);
        t2 = rx_fast_tanh(v->s[2]);
        v->s[2] = rx_clampf(v->s[2] + sub_g * (t1 - t2), -4.0f, 4.0f);
        t2 = rx_fast_tanh(v->s[2]);
        t3 = rx_fast_tanh(v->s[3]);
        v->s[3] = rx_clampf(v->s[3] + sub_g * (t2 - t3), -4.0f, 4.0f);

        out = v->s[3];
    }
    return rx_fast_tanh(out * 1.5f);
}

static float wavefold(float x, float amount)
{
    const float gain = 1.0f + amount * 5.0f;
    const float sc = x * gain;
    const float folded = 4.0f * fabsf(0.25f * sc - floorf(0.25f * sc + 0.75f) + 0.25f) - 1.0f;
    return rx_soft_clip(folded);
}

static float dist_tick(rx_acid_voice* v, float in)
{
    const float d = v->dist_drive;
    float wet = 0.0f;

    switch (v->dist_type) {
    case RX_DIST_POCORAT: {
        const float hp = v->pre_hp_alpha * (v->pre_hp_state + in);
        const float amp = hp * (1.0f + d * d * 40.0f);
        const float max_slew = 0.18f + (1.0f - d) * 0.40f;
        v->pre_hp_state = hp - in;
        v->slew_state += rx_clampf(amp - v->slew_state, -max_slew, max_slew);
        wet = rx_fast_tanh(v->slew_state * 1.6f) * 0.85f;
        break;
    }
    case RX_DIST_TUBE: {
        float sat = rx_soft_clip(in * (1.0f + d * 24.0f));
        if (sat > 0.0f)
            sat = powf(sat, 0.94f);
        wet = sat * 0.90f;
        break;
    }
    case RX_DIST_HARDCLIP: {
        const float clipped = rx_clampf(in * (1.0f + d * 35.0f) * 0.8f, -0.95f, 0.95f);
        wet = rx_fast_tanh(clipped * 1.2f) * 0.85f;
        break;
    }
    case RX_DIST_GERMANIUM: {
        const float biased = in * (1.0f + d * 45.0f) + 0.18f * d * d;
        const float c = biased > 0.0f ? rx_diode_clip(biased * 1.4f) : rx_fast_tanh(biased * 2.1f);
        wet = (c - 0.12f * d) * 0.80f;
        break;
    }
    case RX_DIST_WAVEFOLDER:
        wet = wavefold(in, d) * 0.80f;
        break;
    default:
        return in;
    }

    v->post_lp_state += v->post_lp_alpha * (wet - v->post_lp_state);
    return (1.0f - v->dist_mix) * in + v->dist_mix * v->post_lp_state;
}

float rx_acid_tick(rx_acid_voice* v)
{
    float raw, filtered, out;

    /* idle fast path: keep CPU at zero when the voice is silent */
    if (!v->gate && v->vca_env < 1e-5f && fabsf(v->s[3]) < 1e-5f) {
        v->vca_env = 0.0f;
        return 0.0f;
    }

    /* 1. capacitor slide */
    v->current_hz += (v->target_hz * v->bend_factor - v->current_hz) * v->slide_coeff;

    /* 2. VCO */
    raw = osc_tick(v, v->current_hz);

    /* 3. envelopes */
    v->vcf_env *= v->has_accent ? v->c_accent : v->c_normal;
    v->acc_env *= v->c_accent;
    v->vca_env *= v->gate ? v->c_hold : v->c_release;

    /* 4. ladder */
    filtered = ladder_tick(v, raw, v->vcf_env, v->acc_env * v->accent_amt);

    /* 5. VCA + accent boost */
    out = filtered * v->vca_env * (1.0f + v->acc_env * v->accent_amt * 0.45f);

    /* 6. distortion */
    return dist_tick(v, out);
}
