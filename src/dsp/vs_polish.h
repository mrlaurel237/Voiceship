// VoiceShift — « finition » de la voix pour le moteur Rapide (modes Soigné et Maximum).
// Égaliseur féminin (coupe-bas 120 Hz, moins de « poitrine » à 230 Hz, présence à 3,8 kHz),
// de-esser (adoucit les « s ») et limiteur doux. Aucune allocation, aucun verrou : utilisable
// dans le rappel audio. Mêmes réglages que la sortie du moteur Naturel.
#ifndef VS_POLISH_H
#define VS_POLISH_H
#include <math.h>
#include <string.h>

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } VSPBq;

typedef struct {
    float sr;
    VSPBq eq[4]; int neq;
    VSPBq side;
    float envS, envF, gain, aFast, rSlow;
} VSPolish;

static inline void vsp_bq(VSPBq *q, int type, float fc, float fs, float Q, float gainDb) {   // RBJ
    float A = powf(10.f, gainDb / 40.f);
    float w = 2.f * (float)M_PI * fc / fs, c = cosf(w), s = sinf(w), al = s / (2.f * Q);
    float b0, b1, b2, a0, a1, a2;
    if (type == 1) { b0 = (1.f + c) * 0.5f; b1 = -(1.f + c); b2 = b0; a0 = 1.f + al; a1 = -2.f * c; a2 = 1.f - al; }
    else { b0 = 1.f + al * A; b1 = -2.f * c; b2 = 1.f - al * A; a0 = 1.f + al / A; a1 = -2.f * c; a2 = 1.f - al / A; }
    q->b0 = b0 / a0; q->b1 = b1 / a0; q->b2 = b2 / a0; q->a1 = a1 / a0; q->a2 = a2 / a0; q->z1 = q->z2 = 0.f;
}
static inline float vsp_run(VSPBq *q, float x) {
    float y = q->b0 * x + q->z1;
    q->z1 = q->b1 * x - q->a1 * y + q->z2;
    q->z2 = q->b2 * x - q->a2 * y;
    return y;
}

static inline void vs_polish_init(VSPolish *p, float sr) {
    memset(p, 0, sizeof *p);
    p->sr = sr;
    vsp_bq(&p->eq[0], 1, 120.f, sr, 0.5412f, 0.f);
    vsp_bq(&p->eq[1], 1, 120.f, sr, 1.3066f, 0.f);
    vsp_bq(&p->eq[2], 2, 230.f, sr, 0.9f, -2.5f);
    p->neq = 3;
    if (sr * 0.5f > 6000.f) { vsp_bq(&p->eq[3], 2, 3800.f, sr, 0.8f, 3.f); p->neq = 4; }
    float fs = sr * 0.45f < 5000.f ? sr * 0.3f : 5000.f;
    vsp_bq(&p->side, 1, fs, sr, 0.707f, 0.f);
    p->aFast = 1.f - expf(-1.f / (0.0007f * sr));
    p->rSlow = 1.f - expf(-1.f / (0.05f * sr));
    p->gain = 1.f;
}

static inline void vs_polish_run(VSPolish *p, float *x, int n, int eq, int deesser) {
    for (int i = 0; i < n; i++) {
        float v = x[i];
        if (eq) for (int k = 0; k < p->neq; k++) v = vsp_run(&p->eq[k], v);
        if (deesser) {
            float sd = vsp_run(&p->side, v);
            float as = fabsf(sd), af = fabsf(v);
            p->envS += (as - p->envS) * (as > p->envS ? p->aFast : p->rSlow);
            p->envF += (af - p->envF) * (af > p->envF ? p->aFast : p->rSlow);
            float ratio = p->envS / (p->envF + 1e-6f);
            float tg = (p->envS > 0.01f && ratio > 0.45f) ? 0.45f / ratio : 1.f;
            if (tg < 0.3f) tg = 0.3f;
            p->gain += (tg - p->gain) * (tg < p->gain ? p->aFast : p->rSlow);
            v -= (1.f - p->gain) * sd;
        }
        if (eq) v *= 1.2f;                       // compense le volume retiré par le coupe-bas
        float av = fabsf(v);
        if (av > 0.85f) v = (v > 0 ? 1.f : -1.f) * (0.85f + 0.15f * tanhf((av - 0.85f) / 0.15f));
        x[i] = v != v ? 0.f : v;
    }
}
#endif
