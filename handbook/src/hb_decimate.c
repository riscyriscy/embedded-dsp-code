/* Source: Embedded DSP Handbook, Chapter 8 (Decimation: reducing the sample rate).
 * Code from the Embedded DSP Handbook; MIT License.
 * Naive decimate-by-M on the float fir_filter_t (FIR_TAPS = 32). */
#include "hb_decimate.h"

// Naive (but easy to reason about) decimate-by-M: filter every sample, keep every Mth output.
// Wasteful - computes M-1 outputs for every 1 you keep - but a correct starting point.
// Returns a bool plus an out-parameter rather than a sentinel value: a sentinel return (an
// INT32_MIN "no output this cycle" marker, for instance) is easy for a careless caller to
// mistake for real data, injecting a huge, silent spike into whatever consumes the output.
bool decimate_naive(fir_filter_t *f, int16_t input, int decim_factor, int *sample_count,
                      float *output) {
    float filtered = fir_process(f, (float)input);       // Chapter 2's float FIR
    if (++(*sample_count) < decim_factor) return false;  // *output not written this time
    *sample_count = 0;                                   // stays below decim_factor
    *output = filtered;
    return true;        // *output is a valid, real sample this cycle
}
