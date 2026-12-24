/* Source: Embedded DSP Handbook, Chapter 11 (Preamble acquisition: finding the packet before locking onto anything).
 * preamble_corr_t, preamble_correlate().  MIT License. */
#ifndef HB_PREAMBLE_H
#define HB_PREAMBLE_H

#include <stdint.h>

// Sliding correlator on I and Q. It runs before carrier lock, so the carrier phase is unknown:
// compare the magnitude of the complex correlation, and divide by the energy in the window so
// one threshold works at any signal level. Long preambles often use an FFT-based correlator.
#define PREAMBLE_LEN 32   // preamble length in samples (the N above)

typedef struct {
    int16_t i[PREAMBLE_LEN], q[PREAMBLE_LEN];   // the last PREAMBLE_LEN received samples
    int idx;                                     // next slot to write, the oldest sample
    int64_t energy;                              // running sum of i^2 + q^2 over the window
} preamble_corr_t;

/* ---- function prototypes / shared state ---- */
float preamble_correlate(preamble_corr_t *c, const int16_t *ref_i, const int16_t *ref_q,
                         int64_t ref_energy, int16_t in_i, int16_t in_q);

#endif /* HB_PREAMBLE_H */
