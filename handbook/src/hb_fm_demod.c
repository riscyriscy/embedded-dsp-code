/* Source: Embedded DSP Handbook, Chapter 9 (section 3, FM demodulation via I/Q).
 * Quadrature FM discriminator (cross product, no atan2). */
#include "hb_fm_demod.h"

// i, q: Q15 range. Returns sin(phase step) in Q15, saturated.
int32_t fm_demod_process(fm_demod_t *d, int32_t i, int32_t q) {
    int64_t cross = (int64_t)d->i_prev * q - (int64_t)d->q_prev * i;
    int64_t power = (int64_t)i * i + (int64_t)q * q;
    d->i_prev = i;
    d->q_prev = q;
    if (power < FM_MIN_POWER) return 0;
    int64_t out = (cross * 32768) / power;   // one 64-bit divide per sample
    if (out > 32767) out = 32767;
    if (out < -32768) out = -32768;
    return (int32_t)out;
}
