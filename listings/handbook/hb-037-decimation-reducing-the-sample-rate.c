/*
 * Embedded DSP Handbook, Chapter 8: Multirate DSP: Decimation, Interpolation, and CIC Filters / Decimation: reducing the sample rate
 * Listing 38 of 126 (index 37, counting from 0 in book order), exactly as it appears in the book.
 * Status: tested | Built as: src/hb_decimate.c include/hb_decimate.h | Checked by: tests/test_B_decimate.c: decimate_naive vs direct convolution M=1..8, bool/out-param contract, counter
 * MIT License. The compiled modules under field-manual/ and handbook/ contain this text, with includes and prototypes added where C needs them.
 */
// Naive (but easy to reason about) decimate-by-M: filter every sample, keep every Mth output.
// Wasteful - computes M-1 outputs for every 1 you keep - but a correct starting point.
// Returns true when it has written a sample through `output`, so "no output this call"
// cannot be mistaken for data.
bool decimate_naive(fir_filter_t *f, int16_t input, int decim_factor, int *sample_count,
                      float *output) {
    float filtered = fir_process(f, (float)input);       // Chapter 2's float FIR
    if (++(*sample_count) < decim_factor) return false;  // *output not written this time
    *sample_count = 0;                                   // stays below decim_factor
    *output = filtered;
    return true;        // *output is a valid, real sample this cycle
}
