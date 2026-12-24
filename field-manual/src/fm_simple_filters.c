/* DC blocker, one-pole lowpass, notch filter, Q15 multiplies.
 * Source: Field Manual, Chapter 2. */
#include "fm_simple_filters.h"

int32_t dc_blocker_process(dc_blocker_t *f, int32_t x) {
    int64_t y = (int64_t)(x - f->prev_x) * 32768       // input step, Q15
              + (((int64_t)f->r_q15 * f->prev_y) >> 15);
    f->prev_x = x;
    f->prev_y = y;
    return (int32_t)((y + (1 << 14)) >> 15);   // round to the integer output
}

int32_t one_pole_lpf_process(one_pole_lpf_t *f, int32_t x) {
    int32_t diff = x - f->state;
    f->state += (int32_t)(((int64_t)f->alpha_q15 * diff) >> 15);
    return f->state;
}

void design_notch_biquad(notch_q30_t *n, float f0_hz, float fs_hz, float q) {
    double w0 = 2.0 * 3.14159265358979323846 * f0_hz / fs_hz;   // double: init time only
    double a0 = 1.0 + sin(w0) / (2.0 * q);
    double one = (double)(1 << 30);
    n->b0 = n->b2 = (int32_t)lrint(one / a0);
    n->b1 = n->a1 = (int32_t)lrint(one * (-2.0 * cos(w0)) / a0);
    n->a2 = (int32_t)lrint(one * (2.0 - a0) / a0);
    n->x1 = n->x2 = n->y1 = n->y2 = 0;
}

int16_t notch_process(notch_q30_t *n, int16_t x) {
    int64_t ff = (int64_t)n->b0 * x + (int64_t)n->b1 * n->x1 + (int64_t)n->b2 * n->x2;
    int64_t acc = ff * 16384 - (int64_t)n->a1 * n->y1 - (int64_t)n->a2 * n->y2;
    int64_t y = (acc + (1 << 29)) >> 30;
    if (y > (1 << 30)) y = 1 << 30;          // keeps the next sum inside 64 bits
    if (y < -(1 << 30)) y = -(1 << 30);
    n->x2 = n->x1;  n->x1 = x;
    n->y2 = n->y1;  n->y1 = (int32_t)y;
    int64_t out = (y + (1 << 13)) >> 14;
    if (out > 32767) out = 32767;
    if (out < -32768) out = -32768;
    return (int16_t)out;
}

int32_t q15_mul_round(int32_t a, int32_t b) {
    int64_t product = (int64_t)a * b;
    return (int32_t)((product + (1 << 14)) >> 15);
}

// Round toward zero: the result is never larger in magnitude than the true product, so a
// recursion with |a| < 1 and zero input decays all the way to 0.
int32_t q15_mul_toward_zero(int32_t a, int32_t b) {
    return (int32_t)(((int64_t)a * b) / 32768);       // C division truncates toward zero
}
