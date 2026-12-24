/* Source: Embedded DSP Handbook, Chapter 9 (section 3, FM demodulation via I/Q).
 * Quadrature FM discriminator (cross product, no atan2). */
#ifndef HB_FM_DEMOD_H
#define HB_FM_DEMOD_H

#include <stdint.h>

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

/* ---- function prototypes / shared state ---- */
int32_t fm_demod_process(fm_demod_t *d, int32_t i, int32_t q);

#endif /* HB_FM_DEMOD_H */
