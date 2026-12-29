/*
 * Embedded DSP Field Manual, Chapter 2: Filters You Ship / Three filters that do not need a design tool
 * Listing 14 of 72 (index 13, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: include/fm_simple_filters.h src/fm_simple_filters.c | Checked by: tests/test_filters.c (DC blocker removes positive and negative DC; vs double-precision reference)
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// DC blocker: removes DC offset (sensor bias, mixer LO leakage). R close to 1.0
// (0.995-0.9997) sets the cutoff - closer to 1.0 = lower cutoff, slower settling.
// prev_y is the previous output with 15 extra fraction bits. Held as a plain
// integer, the feedback product would be rounded down by up to 1 LSB per
// sample, and the loop's 1/(1-R) gain (200x at R = 0.995) would turn that
// into a dead band that never removes a negative DC offset.
typedef struct { int32_t prev_x; int64_t prev_y; int32_t r_q15; } dc_blocker_t;

int32_t dc_blocker_process(dc_blocker_t *f, int32_t x) {
    int64_t y = (int64_t)(x - f->prev_x) * 32768       // input step, Q15
              + (((int64_t)f->r_q15 * f->prev_y) >> 15);
    f->prev_x = x;
    f->prev_y = y;
    return (int32_t)((y + (1 << 14)) >> 15);   // round to the integer output
}

// One-pole lowpass: one multiply-add, no design tool. alpha (Q15) sets the cutoff -
// smaller alpha = more smoothing.
// The update floors, so a rising step stops up to about 1/alpha counts short
// of its target (50 for alpha = 0.02, 1 for alpha = 0.8) while a falling step
// lands exactly; for small alpha, keep extra fractional bits in the state as
// dc_blocker_t does.
typedef struct { int32_t state; int32_t alpha_q15; } one_pole_lpf_t;

int32_t one_pole_lpf_process(one_pole_lpf_t *f, int32_t x) {
    int32_t diff = x - f->state;
    f->state += (int32_t)(((int64_t)f->alpha_q15 * diff) >> 15);
    return f->state;
}

// Notch: null one frequency, the standard fix for 50/60 Hz mains hum. Q2.14 is too coarse for
// this: at low f0/fs the poles and zeros sit so close to z = 1 that rounding moves them, and a
// notch can end up amplifying. So the notch gets Q2.30 coefficients, Direct Form I, a 64-bit
// sum (SMLAL on Cortex-M), and 14 extra fraction bits in the output history.
typedef struct {
    int32_t b0, b1, b2, a1, a2;   // Q2.30, a0 normalized to 1
    int32_t x1, x2;               // last two inputs
    int32_t y1, y2;               // last two outputs, 14 extra fraction bits
} notch_q30_t;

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
