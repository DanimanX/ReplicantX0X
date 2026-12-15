/*
 * ReplicantX0X - portable DSP core
 * rx_drums.c : drum kits: TR-909 (port of Replicant909 voices) + TR-707 / TR-808
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "rx_drums.h"

const char* const rx_drum_short_names[RX_DRUM_VOICES] = {
    "BD", "SD", "LT", "MT", "HT", "RS", "CP", "CH", "OH", "CC", "RC"
};

static const char* const rx_kit_names[RX_KIT_COUNT] = { "909", "707", "808" };

static const char* const rx_voice_short_808[RX_DRUM_VOICES] = {
    "BD", "SD", "LT", "MT", "HT", "CL", "CP", "CH", "OH", "CC", "RC"
};

static const char* const rx_voice_full_909[RX_DRUM_VOICES] = {
    "BASS DRUM", "SNARE DRUM", "LOW TOM", "MID TOM", "HI TOM", "RIM SHOT",
    "HAND CLAP", "CLOSED HAT", "OPEN HAT", "CRASH", "RIDE"
};

static const char* const rx_voice_full_808[RX_DRUM_VOICES] = {
    "BASS DRUM", "SNARE DRUM", "LOW TOM", "MID TOM", "HI TOM", "RIM/CLAVE",
    "HAND CLAP", "CLOSED HAT", "OPEN HAT", "CRASH", "RIDE"
};

const char* rx_drums_kit_name(int kit)
{
    return rx_kit_names[rx_clampi(kit, 0, RX_KIT_COUNT - 1)];
}

const char* rx_drums_voice_name(int kit, int voice)
{
    if (voice < 0 || voice >= RX_DRUM_VOICES)
        return "?";
    return kit == RX_KIT_808 ? rx_voice_full_808[voice] : rx_voice_full_909[voice];
}

const char* rx_drums_voice_short(int kit, int voice)
{
    if (voice < 0 || voice >= RX_DRUM_VOICES)
        return "??";
    return kit == RX_KIT_808 ? rx_voice_short_808[voice] : rx_drum_short_names[voice];
}

int rx_drums_param_used(int kit, int voice, int p)
{
    if (p < 0 || p >= RX_DP_COUNT)
        return 0;
    if (p >= RX_DP_LEVEL)
        return 1;
    if (kit == RX_KIT_909) {
        switch (voice) {
        case RX_BD: return p == RX_DP_TUNE || p == RX_DP_DECAY || p == RX_DP_ATTACK;
        case RX_SD: return 1;
        case RX_CP: return p == RX_DP_DECAY || p == RX_DP_TONE;
        default:    return p == RX_DP_TUNE || p == RX_DP_DECAY;
        }
    }
    if (kit == RX_KIT_707) {
        switch (voice) {
        case RX_BD: return p == RX_DP_TUNE || p == RX_DP_DECAY || p == RX_DP_ATTACK;
        case RX_SD: return 1;
        case RX_LT: case RX_MT: case RX_HT: return p == RX_DP_TUNE || p == RX_DP_DECAY || p == RX_DP_TONE;
        case RX_CP: return p == RX_DP_DECAY || p == RX_DP_TONE;
        default:    return p == RX_DP_TUNE || p == RX_DP_DECAY;
        }
    }
    switch (voice) {
    case RX_BD: return p == RX_DP_TUNE || p == RX_DP_DECAY || p == RX_DP_ATTACK;
    case RX_SD: return 1;
    case RX_CP: return p == RX_DP_DECAY || p == RX_DP_TONE;
    default:    return p == RX_DP_TUNE || p == RX_DP_DECAY;
    }
}

/* ================================================================ ROM */
static int8_t rom_ch[RX_ROM_CH_LEN];
static int8_t rom_oh[RX_ROM_OH_LEN];
static int8_t rom_cc[RX_ROM_CC_LEN];
static int8_t rom_rc[RX_ROM_RC_LEN];
static int    rom_ready = 0;

static int8_t quantize6(float s)
{
    int q;
    s = rx_clampf(s, -0.999f, 0.999f);
    q = (int)lroundf(s * 31.5f);
    return (int8_t)rx_clampi(q, -32, 31);
}

static float decode6(int8_t v)
{
    return (float)v * (1.0f / 31.5f);
}

void rx_drums_build_rom(void)
{
    static const float hat_modes[6] = { 317.0f, 466.0f, 628.0f, 795.0f, 1045.0f, 1412.0f };
    static const float shimmer[5]   = { 2850.0f, 4120.0f, 6380.0f, 8900.0f, 12400.0f };
    static const float crash_modes[12] = {
        245.0f, 380.0f, 512.0f, 720.0f, 960.0f, 1340.0f,
        1820.0f, 2450.0f, 3600.0f, 5200.0f, 7800.0f, 11200.0f
    };
    static const float ride_modes[10] = {
        310.0f, 485.0f, 715.0f, 1120.0f, 1680.0f,
        2450.0f, 2840.0f, 3950.0f, 5800.0f, 9400.0f
    };
    rx_noise rng;
    int i, m;

    if (rom_ready)
        return;

    rx_noise_seed(&rng, 0x90909090u);

    /* Closed hi-hat */
    for (i = 0; i < RX_ROM_CH_LEN; ++i) {
        const float t = (float)i / (float)RX_ROM_RATE;
        float metal = 0.0f, noise, atk, env;
        for (m = 0; m < 6; ++m) {
            const float ph = fmodf(t * hat_modes[m], 1.0f);
            metal += (ph < 0.5f ? 0.6f : -0.6f) * (1.0f / (1.0f + 0.15f * (float)m));
        }
        for (m = 0; m < 5; ++m)
            metal += 0.22f * sinf(t * shimmer[m] * RX_TWO_PI);
        noise = rx_noise_next(&rng) * 0.75f;
        atk = rx_minf(1.0f, t * 1800.0f);
        env = atk * expf(-t * 22.0f);
        rom_ch[i] = quantize6((metal * 0.45f + noise * 0.55f) * env * 1.55f);
    }

    /* Open hi-hat */
    for (i = 0; i < RX_ROM_OH_LEN; ++i) {
        const float t = (float)i / (float)RX_ROM_RATE;
        float metal = 0.0f, noise, atk, env;
        for (m = 0; m < 6; ++m) {
            const float ph = fmodf(t * hat_modes[m], 1.0f);
            metal += (ph < 0.5f ? 0.55f : -0.55f) * (1.0f / (1.0f + 0.12f * (float)m));
        }
        for (m = 0; m < 5; ++m)
            metal += 0.28f * sinf(t * shimmer[m] * RX_TWO_PI + 0.3f * (float)m);
        noise = rx_noise_next(&rng) * 0.70f;
        atk = rx_minf(1.0f, t * 1500.0f);
        env = atk * expf(-t * 4.5f);
        rom_oh[i] = quantize6((metal * 0.42f + noise * 0.58f) * env * 1.45f);
    }

    /* Crash */
    for (i = 0; i < RX_ROM_CC_LEN; ++i) {
        const float t = (float)i / (float)RX_ROM_RATE;
        float modes = 0.0f, noise, atk, env;
        for (m = 0; m < 12; ++m) {
            const float detune = 1.0f + 0.003f * sinf(t * 7.5f + (float)m);
            modes += 0.18f * sinf(t * crash_modes[m] * detune * RX_TWO_PI);
        }
        noise = rx_noise_next(&rng) * 0.82f;
        atk = rx_minf(1.0f, t * 1200.0f);
        env = atk * expf(-t * 2.2f);
        rom_cc[i] = quantize6((modes * 0.40f + noise * 0.60f) * env * 1.5f);
    }

    /* Ride */
    for (i = 0; i < RX_ROM_RC_LEN; ++i) {
        const float t = (float)i / (float)RX_ROM_RATE;
        float modes = 0.0f, noise, atk, env;
        for (m = 0; m < 10; ++m) {
            const float w = (m == 6) ? 0.35f : 0.12f;
            modes += w * sinf(t * ride_modes[m] * RX_TWO_PI);
        }
        noise = rx_noise_next(&rng) * 0.48f;
        atk = rx_minf(1.0f, t * 1600.0f);
        env = atk * expf(-t * 1.8f);
        rom_rc[i] = quantize6((modes * 0.62f + noise * 0.38f) * env * 1.4f);
    }

    rom_ready = 1;
}

const int8_t* rx_drums_rom(int which, int* length)
{
    rx_drums_build_rom();
    switch (which) {
    case RX_CH: *length = RX_ROM_CH_LEN; return rom_ch;
    case RX_OH: *length = RX_ROM_OH_LEN; return rom_oh;
    case RX_CC: *length = RX_ROM_CC_LEN; return rom_cc;
    case RX_RC: *length = RX_ROM_RC_LEN; return rom_rc;
    default: *length = 0; return 0;
    }
}

/* ================================================================ kit */
void rx_drums_init(rx_drum_kit* kit, float sample_rate)
{
    static const uint32_t seeds[RX_DRUM_VOICES] = {
        0xbd909bd1u, 0x5d9095d1u, 0x70909000u, 0x70909001u, 0x70909002u,
        0x12345671u, 0xc1909a11u, 0x0c4c4c4cu, 0x0f4f4f4fu, 0x0cc0cc0cu, 0x0dc0dc0du
    };
    int i;

    rx_math_init();
    rx_drums_build_rom();

    kit->kit = RX_KIT_909;
    kit->sr = sample_rate < 8000.0f ? 8000.0f : sample_rate;
    for (i = 0; i < RX_DRUM_VOICES; ++i) {
        rx_drum_voice* v = &kit->v[i];
        int b;
        for (b = 0; b < (int)sizeof(*v); ++b)
            ((uint8_t*)v)[b] = 0;
        v->id = i;
        v->sr = kit->sr;
        v->dt = 1.0f / kit->sr;
        v->tune = v->decay = v->tone = v->attack = 0.5f;
        v->level = 0.8f;
        v->choke_c = powf(0.965f, 44100.0f / kit->sr);
        rx_noise_seed(&v->noise, seeds[i]);
    }
}

void rx_drums_reset(rx_drum_kit* kit)
{
    int i;
    for (i = 0; i < RX_DRUM_VOICES; ++i) {
        kit->v[i].active = 0;
        kit->v[i].peak = 0.0f;
        rx_svf_reset(&kit->v[i].svf);
    }
}

void rx_drums_set_kit(rx_drum_kit* kit, int kit_id)
{
    kit->kit = rx_clampi(kit_id, 0, RX_KIT_COUNT - 1);
    rx_drums_reset(kit);
}

void rx_drums_apply_params(rx_drum_kit* kit, const uint8_t params[RX_DRUM_VOICES][RX_DP_COUNT])
{
    int i;
    for (i = 0; i < RX_DRUM_VOICES; ++i) {
        rx_drum_voice* v = &kit->v[i];
        v->tune   = rx_p01(params[i][RX_DP_TUNE]);
        v->decay  = rx_p01(params[i][RX_DP_DECAY]);
        v->tone   = rx_p01(params[i][RX_DP_TONE]);
        v->attack = rx_p01(params[i][RX_DP_ATTACK]);
        v->level  = rx_p01(params[i][RX_DP_LEVEL]);
    }
}

static float rate_coeff(float rate, float sr)
{
    return expf(-rate / sr);
}

static int trigger_707(rx_drum_kit* kit, rx_drum_voice* v, int voice, float velocity, float accent)
{
    const float sr = v->sr;
    float tr, ds;
    switch (voice) {
    case RX_BD:
        tr = exp2f((v->tune - 0.5f) * 1.2f);
        v->k1 = 62.0f * tr;
        v->k2 = 190.0f * tr * (1.0f + 0.3f * accent);
        v->k3 = 0.0f;
        v->c1 = rate_coeff(150.0f, sr);
        v->c2 = rate_coeff(22.0f, sr);
        ds = 0.09f + v->decay * 0.55f;
        v->c3 = rate_coeff(1.0f / ds, sr);
        v->c4 = rate_coeff(320.0f, sr);
        v->c5 = rate_coeff(460.0f, sr);
        rx_svf_set(&v->svf, 3200.0f * tr, 1.6f, sr);
        v->f1 = (0.08f + v->attack * 1.1f) * (1.0f + 0.4f * accent);
        v->gain = velocity * (1.0f + accent * 0.4f) * v->level * 1.35f;
        return 1;
    case RX_SD:
        tr = exp2f((v->tune - 0.5f) * 1.4f);
        v->f1 = 215.0f * tr / sr;
        v->f2 = 335.0f * tr / sr;
        v->c1 = rate_coeff(90.0f, sr);
        v->c2 = rate_coeff(28.0f / (0.45f + v->decay), sr);
        ds = 0.22f + v->attack * 0.85f;
        v->c3 = rate_coeff(26.0f / ds, sr);
        v->c4 = rate_coeff(11.0f / ds, sr);
        rx_svf_set(&v->svf, 2400.0f + v->tone * 3200.0f, 1.6f, sr);
        v->k1 = 1.05f - v->tone * 0.30f;
        v->k2 = (0.55f + v->attack * 1.1f) * (0.7f + v->tone * 0.6f);
        v->gain = velocity * (1.0f + accent * 0.5f) * v->level * 1.25f;
        return 1;
    case RX_LT:
    case RX_MT:
    case RX_HT: {
        const float nominal = voice == RX_LT ? 108.0f : (voice == RX_MT ? 152.0f : 205.0f);
        tr = exp2f((v->tune - 0.5f) * 1.4f);
        v->f1 = nominal * tr / sr;
        v->k1 = 0.55f + 0.25f * accent;
        v->c1 = rate_coeff(34.0f, sr);
        ds = 0.10f + v->decay * 0.70f;
        v->c2 = rate_coeff(6.0f / ds, sr);
        v->c3 = rate_coeff(230.0f, sr);
        v->gain = velocity * (1.0f + accent * 0.45f) * v->level * 1.25f;
        return 1;
    }
    case RX_RS: /* rim / cowbell-ish */
        tr = exp2f((v->tune - 0.5f) * 1.0f);
        v->f1 = 540.0f * tr / sr;
        v->f2 = 800.0f * tr / sr;
        v->f3 = 1240.0f * tr / sr;
        v->c1 = rate_coeff(70.0f / (0.35f + v->decay), sr);
        v->gain = velocity * (1.0f + accent * 0.5f) * v->level * 1.6f;
        return 1;
    case RX_CP:
        ds = 0.18f + v->decay * 1.4f;
        v->k1 = 0.007f * sr;
        v->k2 = 0.0f;
        v->c1 = expf(-4.5f / v->k1);
        v->c2 = rate_coeff(9.0f / ds, sr);
        rx_svf_set(&v->svf, 1500.0f * exp2f((v->tone - 0.5f) * 1.0f), 1.8f, sr);
        v->gain = velocity * (1.0f + accent * 0.45f) * v->level * 2.0f;
        return 1;
    case RX_CH:
    case RX_OH:
    case RX_CC:
    case RX_RC: {
        float rate, ffreq;
        if (voice == RX_CH)
            kit->v[RX_OH].choking = kit->v[RX_OH].active;
        if (voice == RX_CC || voice == RX_RC)
            tr = exp2f((v->tune - 0.5f) * 1.4f);
        else
            tr = exp2f((v->tune - 0.5f) * 0.35f);
        v->playhead = 0.0f;
        v->pstep = ((float)RX_ROM_RATE / sr) * tr;
        v->choking = 0;
        v->choke_gain = 1.0f;
        ds = 0.16f + v->decay * 1.5f;
        rate = voice == RX_CH ? 32.0f / ds : voice == RX_OH ? 6.5f / ds
             : voice == RX_CC ? 1.8f / ds : 1.5f / ds;
        v->c1 = rate_coeff(rate, sr);
        ffreq = voice == RX_RC ? 5600.0f : voice == RX_CC ? 5200.0f : 7200.0f;
        rx_svf_set(&v->svf, ffreq * tr, 1.4f, sr);
        v->gain = velocity * (1.0f + accent * 0.45f) * v->level * 1.45f;
        return 1;
    }
    default:
        return 0;
    }
}

static int trigger_808(rx_drum_kit* kit, rx_drum_voice* v, int voice, float velocity, float accent)
{
    const float sr = v->sr;
    float tr, ds;
    switch (voice) {
    case RX_BD:
        tr = exp2f((v->tune - 0.5f) * 1.2f);
        v->k1 = 48.0f * tr;
        v->k2 = 140.0f * tr * (1.0f + 0.25f * accent);
        v->k3 = 0.0f;
        v->c1 = rate_coeff(90.0f, sr);
        v->c2 = rate_coeff(30.0f, sr);
        ds = 0.35f + v->decay * 1.9f;
        v->c3 = rate_coeff(2.0f / ds, sr);
        v->c4 = rate_coeff(260.0f, sr);
        v->c5 = rate_coeff(380.0f, sr);
        rx_svf_set(&v->svf, 2400.0f * tr, 1.5f, sr);
        v->f1 = (0.06f + v->attack * 0.9f) * (1.0f + 0.35f * accent);
        v->gain = velocity * (1.0f + accent * 0.35f) * v->level * 1.4f;
        return 1;
    case RX_SD:
        tr = exp2f((v->tune - 0.5f) * 1.4f);
        v->f1 = 175.0f * tr / sr;
        v->f2 = 290.0f * tr / sr;
        v->c1 = rate_coeff(75.0f, sr);
        v->c2 = rate_coeff(24.0f / (0.40f + v->decay), sr);
        ds = 0.18f + v->attack * 0.75f;
        v->c3 = rate_coeff(20.0f / ds, sr);
        v->c4 = rate_coeff(8.0f / ds, sr);
        rx_svf_set(&v->svf, 1800.0f + v->tone * 2600.0f, 1.5f, sr);
        v->k1 = 1.05f - v->tone * 0.30f;
        v->k2 = (0.45f + v->attack * 0.9f) * (0.7f + v->tone * 0.6f);
        v->gain = velocity * (1.0f + accent * 0.5f) * v->level * 1.25f;
        return 1;
    case RX_LT:
    case RX_MT:
    case RX_HT: {
        const float nominal = voice == RX_LT ? 80.0f : (voice == RX_MT ? 118.0f : 165.0f);
        tr = exp2f((v->tune - 0.5f) * 1.4f);
        v->f1 = nominal * tr / sr;
        v->k1 = 0.75f + 0.30f * accent;
        v->c1 = rate_coeff(26.0f, sr);
        ds = 0.25f + v->decay * 1.30f;
        v->c2 = rate_coeff(5.0f / ds, sr);
        v->c3 = rate_coeff(150.0f, sr);
        v->gain = velocity * (1.0f + accent * 0.45f) * v->level * 1.35f;
        return 1;
    }
    case RX_RS: /* 808 rimshot / clave */
        tr = exp2f((v->tune - 0.5f) * 1.0f);
        v->f1 = 480.0f * tr / sr;
        v->f2 = 720.0f * tr / sr;
        v->f3 = 1650.0f * tr / sr;
        v->c1 = rate_coeff(55.0f / (0.4f + v->decay), sr);
        v->gain = velocity * (1.0f + accent * 0.5f) * v->level * 1.9f;
        return 1;
    case RX_CP:
        ds = 0.30f + v->decay * 2.2f;
        v->k1 = 0.011f * sr;
        v->k2 = 0.0f;
        v->c1 = expf(-4.5f / v->k1);
        v->c2 = rate_coeff(5.5f / ds, sr);
        rx_svf_set(&v->svf, 1250.0f * exp2f((v->tone - 0.5f) * 1.0f), 1.8f, sr);
        v->gain = velocity * (1.0f + accent * 0.45f) * v->level * 2.2f;
        return 1;
    case RX_CH:
    case RX_OH:
    case RX_CC:
    case RX_RC: {
        float rate, ffreq;
        if (voice == RX_CH)
            kit->v[RX_OH].choking = kit->v[RX_OH].active;
        if (voice == RX_CC || voice == RX_RC)
            tr = exp2f((v->tune - 0.5f) * 1.4f);
        else
            tr = exp2f((v->tune - 0.5f) * 0.35f);
        v->playhead = 0.0f;
        v->pstep = ((float)RX_ROM_RATE / sr) * tr;
        v->choking = 0;
        v->choke_gain = 1.0f;
        ds = 0.18f + v->decay * 1.6f;
        rate = voice == RX_CH ? 30.0f / ds : voice == RX_OH ? 3.2f / ds
             : voice == RX_CC ? 1.2f / ds : 1.0f / ds;
        v->c1 = rate_coeff(rate, sr);
        ffreq = voice == RX_RC ? 5000.0f : voice == RX_CC ? 4500.0f : 6200.0f;
        rx_svf_set(&v->svf, ffreq * tr, 1.4f, sr);
        v->gain = velocity * (1.0f + accent * 0.45f) * v->level * 1.5f;
        return 1;
    }
    default:
        return 0;
    }
}

void rx_drums_trigger(rx_drum_kit* kit, int voice, float velocity, float accent)
{
    rx_drum_voice* v;
    float sr, tr, ds;
    const int kid = kit->kit;

    if (voice < 0 || voice >= RX_DRUM_VOICES)
        return;

    v = &kit->v[voice];
    sr = v->sr;
    velocity = rx_clampf(velocity, 0.05f, 1.0f);
    accent = rx_clampf(accent, 0.0f, 1.0f);

    v->kit = kid;
    v->accent = accent;
    v->t = 0.0f;
    v->ph1 = v->ph2 = v->ph3 = 0.0f;
    v->e1 = v->e2 = v->e3 = v->e4 = v->e5 = 1.0f;
    rx_svf_reset(&v->svf);
    v->active = 1;

    if (kid == RX_KIT_707 && trigger_707(kit, v, voice, velocity, accent))
        return;
    if (kid == RX_KIT_808 && trigger_808(kit, v, voice, velocity, accent))
        return;

    switch (voice) {
    case RX_BD:
        tr = exp2f((v->tune - 0.5f) * 1.4f);
        v->k1 = 52.0f * tr;                                 /* base Hz */
        v->k2 = 230.0f * (1.0f + 0.45f * accent) * tr;      /* chirp depth */
        v->k3 = 65.0f * tr;                                 /* body settle */
        ds = 0.18f + v->decay * 1.95f;
        v->c1 = rate_coeff(110.0f, sr);
        v->c2 = rate_coeff(22.0f, sr);
        v->c3 = rate_coeff(2.8f / ds, sr);
        v->c4 = rate_coeff(380.0f, sr);
        v->c5 = rate_coeff(520.0f, sr);
        rx_svf_set(&v->svf, 2800.0f * tr, 1.8f, sr);
        v->f1 = (0.15f + v->attack * 1.35f) * (1.0f + 0.5f * accent); /* click amp */
        v->gain = velocity * (1.0f + accent * 0.45f) * v->level * 1.35f;
        break;

    case RX_SD:
        tr = exp2f((v->tune - 0.5f) * 1.5f);
        v->f1 = 185.0f * tr / sr;
        v->f2 = 340.0f * tr / sr;
        v->c1 = rate_coeff(90.0f, sr);                          /* sweep */
        v->c2 = rate_coeff(17.5f / (0.5f + v->decay), sr);      /* shell body */
        ds = 0.35f + v->attack * 1.65f;                         /* snappy */
        v->c3 = rate_coeff(24.0f / ds, sr);
        v->c4 = rate_coeff(8.0f / ds, sr);
        rx_svf_set(&v->svf, 1600.0f + v->tone * 2200.0f, 1.5f, sr);
        v->k1 = 1.15f - v->tone * 0.35f;
        v->k2 = (0.20f + v->attack * 1.45f) * (0.6f + v->tone * 0.8f);
        v->gain = velocity * (1.0f + accent * 0.5f) * v->level * 1.25f;
        break;

    case RX_LT:
    case RX_MT:
    case RX_HT: {
        const float nominal = voice == RX_LT ? 92.0f : (voice == RX_MT ? 132.0f : 185.0f);
        tr = exp2f((v->tune - 0.5f) * 1.4f);
        v->f1 = nominal * tr / sr;
        v->k1 = 0.80f + 0.35f * accent;
        v->c1 = rate_coeff(30.0f, sr);
        ds = 0.25f + v->decay * 2.1f;
        v->c2 = rate_coeff(6.0f / ds, sr);
        v->c3 = rate_coeff(175.0f, sr);
        v->gain = velocity * (1.0f + accent * 0.45f) * v->level * 1.35f;
        break;
    }

    case RX_RS:
        tr = exp2f((v->tune - 0.5f) * 1.0f);
        v->f1 = 250.0f * tr / sr;
        v->f2 = 495.0f * tr / sr;
        v->f3 = 1580.0f * tr / sr;
        v->c1 = rate_coeff(65.0f / (0.5f + v->decay), sr);
        v->gain = velocity * (1.0f + accent * 0.5f) * v->level * 2.1f;
        break;

    case RX_CP:
        ds = 0.25f + v->decay * 2.2f;
        v->k1 = 0.010f * sr;                                /* burst length (samples) */
        v->k2 = 0.0f;                                       /* burst sample counter */
        v->c1 = expf(-4.5f / v->k1);
        v->c2 = rate_coeff(7.0f / ds, sr);
        rx_svf_set(&v->svf, 1180.0f * exp2f((v->tone - 0.5f) * 1.0f), 1.8f, sr);
        v->gain = velocity * (1.0f + accent * 0.45f) * v->level * 2.3f;
        break;

    case RX_CH:
    case RX_OH:
    case RX_CC:
    case RX_RC: {
        float rate, ffreq;
        if (voice == RX_CH)
            kit->v[RX_OH].choking = kit->v[RX_OH].active; /* hardware choke */

        if (voice == RX_CC || voice == RX_RC)
            tr = exp2f((v->tune - 0.5f) * 1.6f);
        else
            tr = exp2f((v->tune - 0.5f) * 0.35f);

        v->playhead = 0.0f;
        v->pstep = ((float)RX_ROM_RATE / sr) * tr;
        v->choking = 0;
        v->choke_gain = 1.0f;

        ds = 0.22f + v->decay * 2.2f;
        rate = voice == RX_CH ? 26.0f / ds : voice == RX_OH ? 3.6f / ds
             : voice == RX_CC ? 1.35f / ds : 1.15f / ds;
        v->c1 = rate_coeff(rate, sr);

        ffreq = voice == RX_RC ? 5200.0f : voice == RX_CC ? 4800.0f : 6500.0f;
        rx_svf_set(&v->svf, ffreq * tr, 1.4f, sr);
        v->gain = velocity * (1.0f + accent * 0.45f) * v->level * 1.55f;
        break;
    }
    default:
        break;
    }
}

static float diode_waveshaper(float x)
{
    const float v = x + 0.035f * (x * x - 1.0f);
    return rx_fast_tanh(1.45f * v);
}

static float render_pcm(rx_drum_voice* v)
{
    const int8_t* rom;
    int len, i0;
    float frac, s0, s1, raw, out;

    switch (v->id) {
    case RX_CH: rom = rom_ch; len = RX_ROM_CH_LEN; break;
    case RX_OH: rom = rom_oh; len = RX_ROM_OH_LEN; break;
    case RX_CC: rom = rom_cc; len = RX_ROM_CC_LEN; break;
    default:    rom = rom_rc; len = RX_ROM_RC_LEN; break;
    }

    i0 = (int)v->playhead;
    if (i0 >= len - 1) {
        v->active = 0;
        return 0.0f;
    }
    frac = v->playhead - (float)i0;
    s0 = decode6(rom[i0]);
    s1 = decode6(rom[i0 + 1]);
    raw = s0 + frac * (s1 - s0);
    v->playhead += v->pstep;

    if (v->e1 < 0.0003f) {
        v->active = 0;
        return 0.0f;
    }

    if (v->choking) {
        v->choke_gain *= v->choke_c;
        if (v->choke_gain < 0.001f) {
            v->active = 0;
            v->choking = 0;
            return 0.0f;
        }
    }

    rx_svf_tick(&v->svf, raw);
    out = (v->svf.hp * 0.75f + v->svf.bp * 0.45f) * v->e1 * v->choke_gain * v->gain;
    out = rx_fast_tanh(out * 1.25f);
    v->e1 *= v->c1;
    return out;
}

float rx_drum_voice_tick(rx_drum_voice* v)
{
    float out = 0.0f;

    if (!v->active)
        return 0.0f;

    switch (v->id) {
    case RX_BD: {
        const float inst = v->k1 + v->k2 * v->e1 + v->k3 * v->e2;
        float tri, body, click, cn;
        v->ph1 = rx_wrap01(v->ph1 + inst * v->dt);
        tri = (v->ph1 < 0.5f) ? (4.0f * v->ph1 - 1.0f) : (3.0f - 4.0f * v->ph1);
        body = diode_waveshaper(tri);
        if (v->e3 < 0.0003f) {
            v->active = 0;
            return 0.0f;
        }
        rx_svf_tick(&v->svf, rx_noise_next(&v->noise));
        cn = v->svf.bp * v->e5;
        click = (v->e4 * 0.95f + cn * 0.55f) * v->f1;
        out = rx_fast_tanh((body * v->e3 + click) * v->gain * 1.25f);
        v->e1 *= v->c1; v->e2 *= v->c2; v->e3 *= v->c3; v->e4 *= v->c4; v->e5 *= v->c5;
        break;
    }

    case RX_SD: {
        const float sweep = 1.0f + 0.60f * v->e1;
        float shell, snap, filt;
        v->ph1 = rx_wrap01(v->ph1 + v->f1 * sweep);
        v->ph2 = rx_wrap01(v->ph2 + v->f2 * sweep);
        shell = (rx_sin01(v->ph1) * 0.65f + rx_sin01(v->ph2) * 0.35f) * v->e2;
        snap = 0.65f * v->e3 + 0.35f * v->e4;
        if (v->e2 < 0.0003f && snap < 0.0003f) {
            v->active = 0;
            return 0.0f;
        }
        rx_svf_tick(&v->svf, rx_noise_next(&v->noise));
        filt = v->svf.hp * 0.65f + v->svf.bp * 0.55f;
        out = rx_fast_tanh((shell * v->k1 + filt * snap * v->k2) * v->gain * 1.35f);
        v->e1 *= v->c1; v->e2 *= v->c2; v->e3 *= v->c3; v->e4 *= v->c4;
        break;
    }

    case RX_LT:
    case RX_MT:
    case RX_HT: {
        const float sweep = 1.0f + v->k1 * v->e1;
        float body, click;
        v->ph1 = rx_wrap01(v->ph1 + v->f1 * sweep);
        if (v->e2 < 0.0003f) {
            v->active = 0;
            return 0.0f;
        }
        body = rx_sin01(v->ph1) + 0.08f * rx_sin01(rx_wrap01(v->ph1 * 2.0f));
        click = rx_noise_next(&v->noise) * v->e3 * 0.28f;
        out = rx_fast_tanh((body * v->e2 + click) * v->gain * 1.2f);
        v->e1 *= v->c1; v->e2 *= v->c2; v->e3 *= v->c3;
        break;
    }

    case RX_RS: {
        float modal;
        v->ph1 = rx_wrap01(v->ph1 + v->f1);
        v->ph2 = rx_wrap01(v->ph2 + v->f2);
        v->ph3 = rx_wrap01(v->ph3 + v->f3);
        if (v->e1 < 0.0003f) {
            v->active = 0;
            return 0.0f;
        }
        modal = rx_sin01(v->ph1) * 0.40f + rx_sin01(v->ph2) * 0.60f + rx_sin01(v->ph3) * 0.90f;
        out = rx_fast_tanh(modal * v->e1 * v->gain * 1.4f);
        v->e1 *= v->c1;
        break;
    }

    case RX_CP: {
        float amp;
        if (v->t < 0.030f) {
            amp = v->e1;
            v->e1 *= v->c1;
            v->k2 += 1.0f;
            if (v->k2 >= v->k1) {        /* next micro-burst */
                v->k2 -= v->k1;
                v->e1 = 1.0f;
            }
        } else {
            amp = 0.75f * v->e2;
            v->e2 *= v->c2;
        }
        if (v->t > 0.035f && amp < 0.0003f) {
            v->active = 0;
            return 0.0f;
        }
        rx_svf_tick(&v->svf, rx_noise_next(&v->noise));
        out = rx_fast_tanh(v->svf.bp * amp * v->gain * 1.3f);
        break;
    }

    default:
        out = render_pcm(v);
        break;
    }

    v->t += v->dt;
    if (fabsf(out) > v->peak)
        v->peak = fabsf(out);
    return out;
}

/* ================================================================ MIDI map */
static int gm_lookup(int n)
{
    switch (n) {
    case 37: return RX_RS;
    case 38: case 40: return RX_SD;
    case 39: return RX_CP;
    case 41: case 43: return RX_LT;
    case 42: case 44: return RX_CH;
    case 45: case 47: return RX_MT;
    case 46: return RX_OH;
    case 49: case 57: return RX_CC;
    case 48: case 50: return RX_HT;
    case 51: case 53: case 59: return RX_RC;
    default: return -1;
    }
}

int rx_drums_note_to_voice(int note)
{
    static const int chroma[10] = { RX_SD, RX_LT, RX_MT, RX_HT, RX_RS, RX_CP, RX_CH, RX_OH, RX_CC, RX_RC };
    static const int shifts[5] = { -24, -12, 12, 24, 36 };
    int r, i;

    if (note < 0 || note > 127)
        return -1;
    if (note % 12 == 0 || note == 35 || note == 23 || note == 11)
        return RX_BD;
    r = gm_lookup(note);
    if (r >= 0)
        return r;
    if (note >= 61 && note <= 70)
        return chroma[note - 61];
    for (i = 0; i < 5; ++i) {
        r = gm_lookup(note - shifts[i]);
        if (r >= 0)
            return r;
    }
    return -1;
}

int rx_drums_voice_to_note(int voice)
{
    static const int map[RX_DRUM_VOICES] = { 36, 38, 41, 45, 50, 37, 39, 42, 46, 49, 51 };
    return (voice >= 0 && voice < RX_DRUM_VOICES) ? map[voice] : 36;
}
