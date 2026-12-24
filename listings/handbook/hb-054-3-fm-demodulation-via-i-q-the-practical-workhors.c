/*
 * Embedded DSP Handbook, Chapter 9: Modulation / Demodulation and I/Q Signals / 3. FM demodulation via I/Q (the practical workhorse)
 * Listing 55 of 126 (index 54, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: include/hb_fm_demod.h src/hb_fm_demod.c | Checked by: tests/test_B_fm_demod.c: output = A^2 sin(dphi)/2^16, sign, proportional to deviation, small-angle error 1-sin(x)/x quantified, int64 range
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// Complex sample: I(t), Q(t) at time n and n-1
// FM demod output proportional to d(phase)/dt, computed without an atan2 call:
//   cross = I[n-1]*Q[n] - Q[n-1]*I[n] = A[n-1]*A[n]*sin(delta_phase)
// Dividing by the power A[n]^2 removes the signal level, which in a radio moves with range and
// fading. What is left is sin(delta_phase), close to delta_phase for small steps.
// This is the "quadrature FM demodulator" used in essentially every analog FM SDR receiver.

#define FM_MIN_POWER 4096   // below this |I + jQ| is under 64 counts: output 0 (squelch)

typedef struct {
    int32_t i_prev, q_prev;
} fm_demod_t;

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
