/* DC blocker, one-pole lowpass, notch filter, Q15 multiplies.
 * Source: Field Manual, Chapter 2. */
#ifndef FM_SIMPLE_FILTERS_H
#define FM_SIMPLE_FILTERS_H

#include "fm_qformat.h"
#include <math.h>

// DC blocker: removes DC offset (sensor bias, mixer LO leakage). R close to 1.0
// (0.995-0.9997) sets the cutoff - closer to 1.0 = lower cutoff, slower settling.
// prev_y is the previous output with 15 extra fraction bits. Held as a plain
// integer, the feedback product would be rounded down by up to 1 LSB per
// sample, and the loop's 1/(1-R) gain (200x at R = 0.995) would turn that
// into a dead band that never removes a negative DC offset.
typedef struct { int32_t prev_x; int64_t prev_y; int32_t r_q15; } dc_blocker_t;

// One-pole lowpass: one multiply-add, no design tool. alpha (Q15) sets the cutoff -
// smaller alpha = more smoothing.
// The update floors, so a rising step stops up to about 1/alpha counts short
// of its target (50 for alpha = 0.02, 1 for alpha = 0.8) while a falling step
// lands exactly; for small alpha, keep extra fractional bits in the state as
// dc_blocker_t does.
typedef struct { int32_t state; int32_t alpha_q15; } one_pole_lpf_t;

// Notch: null one frequency, the standard fix for 50/60 Hz mains hum. Q2.14 is too coarse for
// this: at low f0/fs the poles and zeros sit so close to z = 1 that rounding moves them, and a
// notch can end up amplifying. So the notch gets Q2.30 coefficients, Direct Form I, a 64-bit
// sum (SMLAL on Cortex-M), and 14 extra fraction bits in the output history.
typedef struct {
    int32_t b0, b1, b2, a1, a2;   // Q2.30, a0 normalized to 1
    int32_t x1, x2;               // last two inputs
    int32_t y1, y2;               // last two outputs, 14 extra fraction bits
} notch_q30_t;

/* ---- function prototypes / shared state ---- */
int32_t dc_blocker_process(dc_blocker_t *f, int32_t x);
int32_t one_pole_lpf_process(one_pole_lpf_t *f, int32_t x);
void design_notch_biquad(notch_q30_t *n, float f0_hz, float fs_hz, float q);
int16_t notch_process(notch_q30_t *n, int16_t x);
int32_t q15_mul_round(int32_t a, int32_t b);
int32_t q15_mul_toward_zero(int32_t a, int32_t b);

#endif /* FM_SIMPLE_FILTERS_H */
