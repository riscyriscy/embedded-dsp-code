/* Source: Embedded DSP Handbook, Chapter 11 (Preamble acquisition: finding the packet before locking onto anything).
 * preamble_corr_t, preamble_correlate().  MIT License. */
#include "hb_preamble.h"

// ref_i, ref_q: the preamble in transmission order. ref_energy: sum of ref_i^2 + ref_q^2.
// Returns |correlation|^2 / (window energy * reference energy), from 0 to 1.
float preamble_correlate(preamble_corr_t *c, const int16_t *ref_i, const int16_t *ref_q,
                         int64_t ref_energy, int16_t in_i, int16_t in_q) {
    int k = c->idx;
    c->energy += (int64_t)in_i * in_i + (int64_t)in_q * in_q
               - (int64_t)c->i[k] * c->i[k] - (int64_t)c->q[k] * c->q[k];
    c->i[k] = in_i;
    c->q[k] = in_q;
    c->idx = (k + 1) % PREAMBLE_LEN;

    int64_t re = 0, im = 0;
    k = c->idx;                                   // the oldest sample meets ref[0]
    for (int n = 0; n < PREAMBLE_LEN; n++) {      // received times conjugate of reference
        re += (int64_t)c->i[k] * ref_i[n] + (int64_t)c->q[k] * ref_q[n];
        im += (int64_t)c->q[k] * ref_i[n] - (int64_t)c->i[k] * ref_q[n];
        k = (k + 1) % PREAMBLE_LEN;
    }
    if (c->energy == 0) return 0.0f;
    return ((float)re * (float)re + (float)im * (float)im)
           / ((float)c->energy * (float)ref_energy);
}
